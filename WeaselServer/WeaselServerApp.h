#pragma once

#include "resource.h"
#include <resource.h>
#include <WeaselIPC.h>
#include <WeaselUI.h>
#include <RimeWithWeasel.h>
#include <WeaselUtility.h>
#include <set>
#include <filesystem>
#include <functional>
#include <memory>

#include "WeaselTrayIcon.h"

namespace fs = std::filesystem;

// TSF activation belongs to application threads. The server's own TSF profile
// does not describe the foreground application's input method. Clients report
// activation through IPC; the timer only checks which reporting thread is foreground.
class IMEProfileMonitor {
 public:
  using Callback = std::function<void(bool)>;
  static std::unique_ptr<IMEProfileMonitor> Start(Callback callback) {
    auto monitor = std::unique_ptr<IMEProfileMonitor>(
        new IMEProfileMonitor(std::move(callback)));
    if (!monitor->Init())
      return nullptr;
    return monitor;
  }
  ~IMEProfileMonitor() {
    if (m_hwnd) {
      KillTimer(m_hwnd, 1);
      DestroyWindow(m_hwnd);
    }
  }
  void Report(DWORD thread_id, bool active) {
    DWORD process_id = 0;
    if (HANDLE thread =
            OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, thread_id)) {
      process_id = GetProcessIdOfThread(thread);
      CloseHandle(thread);
    }
    std::wstring proc_name;
    GetProcessBaseName(process_id, &proc_name);
    char proc_name_utf8[128] = {};
    WideCharToMultiByte(CP_UTF8, 0, proc_name.c_str(), -1, proc_name_utf8,
                        sizeof(proc_name_utf8), nullptr, nullptr);
    char message[256];
    sprintf_s(message, sizeof(message),
              "TSF report: thread=%lu pid=%lu proc=%s active=%d", thread_id,
              process_id, proc_name_utf8, static_cast<int>(active));
    WeaselTraceLog(message);
    if (active) {
      m_active_threads.insert(thread_id);
      m_inactive_threads.erase(thread_id);
    } else {
      m_active_threads.erase(thread_id);
      m_inactive_threads.insert(thread_id);
    }
    Update();
  }
 private:
  explicit IMEProfileMonitor(Callback callback)
      : m_callback(std::move(callback)) {}
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    auto self = reinterpret_cast<IMEProfileMonitor*>(
        GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_TIMER && w == 1 && self) {
      self->Update();
      return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
  }
  bool Init() {
    const WCHAR* name = L"MoonkitIMEProfileMonitorWnd";
    WNDCLASSEXW wc = {sizeof(wc)};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = name;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
      return false;
    m_hwnd = CreateWindowExW(0, name, L"", 0, 0, 0, 0, 0, HWND_MESSAGE,
                             NULL, wc.hInstance, NULL);
    if (!m_hwnd)
      return false;
    SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    if (!SetTimer(m_hwnd, 1, 100, NULL))
      return false;
    Update();
    return true;
  }
  static bool IsTaskbarWindow(HWND hwnd) {
    WCHAR name[64] = {};
    if (!GetClassNameW(hwnd, name, _countof(name)))
      return false;
    return wcscmp(name, L"Shell_TrayWnd") == 0 ||
           wcscmp(name, L"Shell_SecondaryTrayWnd") == 0 ||
           wcscmp(name, L"NotifyIconOverflowWindow") == 0 ||
           wcscmp(name, L"TopLevelWindowForOverflowXamlIsland") == 0;
  }

  static bool GetProcessBaseName(DWORD process_id, std::wstring* name) {
    if (!process_id || !name)
      return false;
    HANDLE process =
        OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id);
    if (!process)
      return false;
    WCHAR path[MAX_PATH] = {};
    DWORD size = _countof(path);
    bool ok = false;
    if (QueryFullProcessImageNameW(process, 0, path, &size)) {
      const WCHAR* base = wcsrchr(path, L'\\');
      *name = base ? base + 1 : path;
      ok = true;
    }
    CloseHandle(process);
    return ok;
  }

  static bool IsShellWindowProcess(DWORD process_id) {
    std::wstring name;
    if (!GetProcessBaseName(process_id, &name))
      return false;
    return _wcsicmp(name.c_str(), L"SearchHost.exe") == 0 ||
           _wcsicmp(name.c_str(), L"StartMenuExperienceHost.exe") == 0 ||
           _wcsicmp(name.c_str(), L"ShellExperienceHost.exe") == 0 ||
           _wcsicmp(name.c_str(), L"LockApp.exe") == 0 ||
           _wcsicmp(name.c_str(), L"TextInputHost.exe") == 0;
  }

  static bool IsMoonkitDialogProcess(DWORD process_id) {
    std::wstring name;
    if (!GetProcessBaseName(process_id, &name))
      return false;
    return _wcsicmp(name.c_str(), L"MoonkitDeployer.exe") == 0 ||
           _wcsicmp(name.c_str(), L"MoonkitSetup.exe") == 0;
  }

  enum class ThreadState { Unknown, Active, Inactive };
  struct ActiveWindowSearch {
    const std::set<DWORD>* active;
    const std::set<DWORD>* inactive;
    ThreadState state;
  };
  static BOOL CALLBACK FindActiveChild(HWND hwnd, LPARAM lParam) {
    auto* search = reinterpret_cast<ActiveWindowSearch*>(lParam);
    DWORD process_id = 0;
    DWORD thread_id = GetWindowThreadProcessId(hwnd, &process_id);
    if (thread_id && search->active->count(thread_id)) {
      search->state = ThreadState::Active;
      return FALSE;
    }
    if (search->state == ThreadState::Unknown && thread_id &&
        search->inactive->count(thread_id)) {
      search->state = ThreadState::Inactive;
    }
    return TRUE;
  }
  ThreadState ClassifyWindow(HWND hwnd) const {
    if (!hwnd)
      return ThreadState::Unknown;
    DWORD process_id = 0;
    DWORD thread_id = GetWindowThreadProcessId(hwnd, &process_id);
    if (thread_id && m_active_threads.count(thread_id))
      return ThreadState::Active;
    ThreadState state = (thread_id && m_inactive_threads.count(thread_id))
                            ? ThreadState::Inactive
                            : ThreadState::Unknown;
    // UWP apps host their visible frame in ApplicationFrameHost; the text
    // service can report from a child CoreWindow thread in the app process.
    ActiveWindowSearch search{&m_active_threads, &m_inactive_threads, state};
    EnumChildWindows(hwnd, FindActiveChild, reinterpret_cast<LPARAM>(&search));
    return search.state;
  }

  void Update() {
    HWND foreground = GetForegroundWindow();
    DWORD process_id = 0;
    GetWindowThreadProcessId(foreground, &process_id);
    const ThreadState state = ClassifyWindow(foreground);
    const bool active = state == ThreadState::Active;
    // Explorer can take focus on button-down, before the tray callback even
    // arrives. Removing the icon here loses button-up, which opens the menu.
    // Keep recording TSF reports, but preserve visibility throughout the
    // taskbar/overflow interaction, shell flyouts and the server's popup menu.
    if (process_id == GetCurrentProcessId() || IsTaskbarWindow(foreground) ||
        (state != ThreadState::Active &&
         (IsShellWindowProcess(process_id) ||
          IsMoonkitDialogProcess(process_id)))) {
      m_hide_after = 0;
      return;
    }
    // No report for this foreground thread yet (e.g. a browser page without
    // an active text field): preserve the last known visibility instead of
    // treating it as another input method.
    if (state == ThreadState::Unknown) {
      m_show_after = 0;
      m_hide_after = 0;
      return;
    }

    const ULONGLONG now = GetTickCount64();
    if (active) {
      m_hide_after = 0;
      if (!m_visible) {
        // Give the system input indicator a moment to switch over before
        // showing our own mode icon, avoiding two status icons overlapping.
        if (!m_show_after)
          m_show_after = now + 200;
        if (now < m_show_after)
          return;
        m_show_after = 0;
        m_visible = true;
        m_callback(true);
      } else {
        m_show_after = 0;
      }
      return;
    }

    // Explicitly reported as another input method/profile: hide immediately
    // so it never overlaps with the other IME's indicator.
    m_show_after = 0;
    m_hide_after = 0;
    if (m_visible) {
      m_visible = false;
      m_callback(false);
    }
  }
  bool m_visible = false;
  ULONGLONG m_hide_after = 0;
  ULONGLONG m_show_after = 0;
  Callback m_callback;
  std::set<DWORD> m_active_threads;
  std::set<DWORD> m_inactive_threads;
  HWND m_hwnd = NULL;
};

class WeaselServerApp {
 public:
  static bool execute(const fs::path& cmd, const std::wstring& args) {
    bool show_window = cmd.filename().wstring() != L"MoonkitDeployer.exe";
    if (!show_window) {
      // Settings/schema dialogs are user-facing; keep other deployer calls silent.
      show_window = args.find(L"/settings") != std::wstring::npos ||
                    args.find(L"/schemas") != std::wstring::npos ||
                    args == L"/dict";
    }
    const int show = show_window ? SW_SHOWNORMAL : SW_HIDE;
    return (uintptr_t)ShellExecuteW(NULL, NULL, cmd.c_str(), args.c_str(), NULL,
                                    show) > 32;
  }

  static bool explore(const fs::path& path) {
    std::wstring quoted_path(L"\"" + path.wstring() + L"\"");
    return (uintptr_t)ShellExecuteW(NULL, L"explore", quoted_path.c_str(), NULL,
                                    NULL, SW_SHOWNORMAL) > 32;
  }

  static bool open(const fs::path& path) {
    return (uintptr_t)ShellExecuteW(NULL, L"open", path.c_str(), NULL, NULL,
                                    SW_SHOWNORMAL) > 32;
  }

  static fs::path install_dir() {
    WCHAR exe_path[MAX_PATH] = {0};
    GetModuleFileNameW(GetModuleHandle(NULL), exe_path, _countof(exe_path));
    return fs::path(exe_path).remove_filename();
  }

 public:
  WeaselServerApp();
  ~WeaselServerApp();
  int Run();

 protected:
  void SetupMenuHandlers();

  weasel::Server m_server;
  weasel::UI m_ui;
  WeaselTrayIcon tray_icon;
  std::unique_ptr<RimeWithWeaselHandler> m_handler;
  std::unique_ptr<IMEProfileMonitor> m_ime_monitor;
};
