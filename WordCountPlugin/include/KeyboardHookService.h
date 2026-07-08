#pragma once

#include <windows.h>

#include <atomic>
#include <functional>
#include <mutex>
#include <set>
#include <thread>

class KeyboardHookService
{
public:
    using KeyPressCallback = std::function<void()>;

    /**
     * 安装运行时低级键盘钩子。
     */
    bool Start(KeyPressCallback callback);

    /**
     * 测试入口：仅初始化状态，不安装真实钩子。
     */
    bool StartForTest(KeyPressCallback callback);

    /**
     * 停止钩子并清理按键状态。
     */
    void Stop();

    /**
     * 供测试和低级钩子回调复用的按键消息处理入口。
     */
    bool HandleKeyboardMessageForTest(UINT message, DWORD vk_code, DWORD scan_code, DWORD flags);

    static HINSTANCE GetHookModuleHandleForTest();

private:
    bool HandleKeyboardMessage(UINT message, DWORD vk_code, DWORD scan_code, DWORD flags);
    static unsigned int BuildKeyId(DWORD vk_code, DWORD scan_code, DWORD flags);

    std::mutex state_mutex_;
    KeyPressCallback callback_;
    std::set<unsigned int> pressed_keys_;
    std::thread hook_thread_;
    std::atomic<DWORD> hook_thread_id_{0};
    std::atomic<bool> running_{false};
    HANDLE stop_event_{nullptr};
};
