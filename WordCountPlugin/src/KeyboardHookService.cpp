#include "KeyboardHookService.h"

#include <atomic>
#include <future>

namespace
{
std::atomic<HHOOK> g_keyboard_hook{nullptr};
std::atomic<KeyboardHookService*> g_service{nullptr};

extern "C" IMAGE_DOS_HEADER __ImageBase;

HINSTANCE GetCurrentModuleInstance()
{
    return reinterpret_cast<HINSTANCE>(&__ImageBase);
}
}

class KeyboardHookServiceState
{
};

LRESULT CALLBACK LowLevelKeyboardProc(int code, WPARAM w_param, LPARAM l_param)
{
    KeyboardHookService* service = g_service.load(std::memory_order_acquire);
    if (code == HC_ACTION && service != nullptr)
    {
        const auto* info = reinterpret_cast<KBDLLHOOKSTRUCT*>(l_param);
        service->HandleKeyboardMessageForTest(static_cast<UINT>(w_param), info->vkCode, info->scanCode, info->flags);
    }

    return CallNextHookEx(g_keyboard_hook.load(std::memory_order_acquire), code, w_param, l_param);
}

bool KeyboardHookService::Start(KeyPressCallback callback)
{
    Stop();

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        callback_ = std::move(callback);
        pressed_keys_.clear();
    }

    running_.store(true, std::memory_order_release);
    hook_thread_id_.store(0, std::memory_order_release);
    stop_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (stop_event_ == nullptr)
    {
        running_.store(false, std::memory_order_release);
        std::lock_guard<std::mutex> lock(state_mutex_);
        callback_ = nullptr;
        return false;
    }

    auto installed = std::make_shared<std::promise<bool>>();
    std::future<bool> installed_result = installed->get_future();
    hook_thread_ = std::thread([this, installed, stop_event = stop_event_]() {
        MSG message{};
        // 先显式创建消息队列，再向 Start() 报告可用，避免 Stop() 投递退出消息时丢失。
        PeekMessageW(&message, nullptr, WM_USER, WM_USER, PM_NOREMOVE);

        hook_thread_id_.store(GetCurrentThreadId(), std::memory_order_release);
        g_service.store(this, std::memory_order_release);

        HHOOK hook = SetWindowsHookExW(
            WH_KEYBOARD_LL,
            LowLevelKeyboardProc,
            GetCurrentModuleInstance(),
            0);
        g_keyboard_hook.store(hook, std::memory_order_release);
        installed->set_value(hook != nullptr);
        if (hook == nullptr)
        {
            g_service.store(nullptr, std::memory_order_release);
            hook_thread_id_.store(0, std::memory_order_release);
            running_.store(false, std::memory_order_release);
            return;
        }

        bool keep_running = true;
        while (keep_running)
        {
            const DWORD wait_result = MsgWaitForMultipleObjects(1, &stop_event, FALSE, INFINITE, QS_ALLINPUT);
            if (wait_result == WAIT_OBJECT_0)
            {
                break;
            }

            if (wait_result != WAIT_OBJECT_0 + 1)
            {
                break;
            }

            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
            {
                if (message.message == WM_QUIT)
                {
                    keep_running = false;
                    break;
                }
            }
        }

        HHOOK installed_hook = g_keyboard_hook.exchange(nullptr, std::memory_order_acq_rel);
        if (installed_hook != nullptr)
        {
            UnhookWindowsHookEx(installed_hook);
        }

        g_service.store(nullptr, std::memory_order_release);
        hook_thread_id_.store(0, std::memory_order_release);
        running_.store(false, std::memory_order_release);
    });

    const bool started = installed_result.get();
    if (!started)
    {
        Stop();
    }

    return started;
}

bool KeyboardHookService::StartForTest(KeyPressCallback callback)
{
    Stop();

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        callback_ = std::move(callback);
        pressed_keys_.clear();
    }

    running_.store(true, std::memory_order_release);
    return true;
}

void KeyboardHookService::Stop()
{
    running_.store(false, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        pressed_keys_.clear();
        callback_ = nullptr;
    }

    if (stop_event_ != nullptr)
    {
        SetEvent(stop_event_);
    }

    HHOOK hook = g_keyboard_hook.exchange(nullptr, std::memory_order_acq_rel);
    if (hook != nullptr)
    {
        UnhookWindowsHookEx(hook);
    }

    const DWORD thread_id = hook_thread_id_.load(std::memory_order_acquire);
    if (thread_id != 0)
    {
        const BOOL posted = PostThreadMessageW(thread_id, WM_QUIT, 0, 0);
        if (posted == FALSE)
        {
            // 退出事件已先行触发，这里只显式检查投递结果，避免失败后仍把退出完全寄托给消息队列。
            (void)GetLastError();
        }
    }

    if (hook_thread_.joinable())
    {
        hook_thread_.join();
    }

    if (stop_event_ != nullptr)
    {
        CloseHandle(stop_event_);
        stop_event_ = nullptr;
    }

    g_service.store(nullptr, std::memory_order_release);
    hook_thread_id_.store(0, std::memory_order_release);
}

bool KeyboardHookService::HandleKeyboardMessageForTest(UINT message, DWORD vk_code, DWORD scan_code, DWORD flags)
{
    return HandleKeyboardMessage(message, vk_code, scan_code, flags);
}

HINSTANCE KeyboardHookService::GetHookModuleHandleForTest()
{
    return GetCurrentModuleInstance();
}

bool KeyboardHookService::HandleKeyboardMessage(UINT message, DWORD vk_code, DWORD scan_code, DWORD flags)
{
    if (!running_.load(std::memory_order_acquire))
    {
        return false;
    }

    const unsigned int key_id = BuildKeyId(vk_code, scan_code, flags);
    KeyPressCallback callback;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        if (!running_.load(std::memory_order_relaxed))
        {
            return false;
        }

        if (message == WM_KEYUP || message == WM_SYSKEYUP)
        {
            pressed_keys_.erase(key_id);
            return false;
        }

        if (message != WM_KEYDOWN && message != WM_SYSKEYDOWN)
        {
            return false;
        }

        const auto [it, inserted] = pressed_keys_.insert(key_id);
        (void)it;
        if (!inserted)
        {
            return false;
        }

        callback = callback_;
    }

    if (callback)
    {
        callback();
    }

    return true;
}

unsigned int KeyboardHookService::BuildKeyId(DWORD vk_code, DWORD scan_code, DWORD flags)
{
    return (static_cast<unsigned int>(vk_code) & 0xFFU) |
           ((static_cast<unsigned int>(scan_code) & 0xFFU) << 8) |
           ((flags & LLKHF_EXTENDED) ? 0x10000U : 0U);
}
