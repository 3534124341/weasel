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
    char message[128];
    sprintf_s(message, sizeof(message), "TSF report: thread=%lu active=%d",
              thread_id, static_cast<int>(active));
    WeaselTraceLog(message);
    if (active)
      m_active_threads.insert(thread_id);
    else
      m_active_threads.erase(thread_id);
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
  void Update() {
    DWORD thread_id = GetWindowThreadProcessId(GetForegroundWindow(), NULL);
    m_callback(thread_id != 0 && m_active_threads.count(thread_id) != 0);
  }
  Callback m_callback;
  std::set<DWORD> m_active_threads;
  HWND m_hwnd = NULL;
};

class WeaselServerApp {
 public:
  static bool execute(const fs::path& cmd, const std::wstring& args) {
    const int show = cmd.filename().wstring() == L"MoonkitDeployer.exe"
                         ? SW_HIDE
                         : SW_SHOWNORMAL;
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
