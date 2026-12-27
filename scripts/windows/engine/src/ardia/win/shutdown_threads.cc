#include "ardia/win/shutdown_threads.h"

#include <windows.h>

#include <tlhelp32.h>

namespace ardia_win {

namespace {

constexpr DWORD kRaiseEveryMs = 10;
constexpr ULONGLONG kLongestQuitMs = 30'000;
constexpr ULONGLONG kLongestLastRaiseMs = 200;

struct Raised {
  DWORD process = 0;
  LONG normal = 0;
};

LONG NormalBasePriority(HANDLE process) {
  switch (::GetPriorityClass(process)) {
    case IDLE_PRIORITY_CLASS:
      return 4;
    case BELOW_NORMAL_PRIORITY_CLASS:
      return 6;
    case ABOVE_NORMAL_PRIORITY_CLASS:
      return 10;
    case HIGH_PRIORITY_CLASS:
      return 13;
    case REALTIME_PRIORITY_CLASS:
      return 24;
    default:
      return 8;
  }
}

Raised ThisProcess() {
  return {::GetCurrentProcessId(), NormalBasePriority(::GetCurrentProcess())};
}

bool RaiseToNormal(DWORD thread_id, DWORD process) {
  const HANDLE thread = ::OpenThread(
      THREAD_SET_LIMITED_INFORMATION | THREAD_QUERY_LIMITED_INFORMATION, FALSE,
      thread_id);
  if (!thread) {
    return false;
  }
  const bool raised = ::GetProcessIdOfThread(thread) == process &&
                      ::SetThreadPriority(thread, THREAD_PRIORITY_NORMAL);
  ::CloseHandle(thread);
  return raised;
}

bool RaiseLowThreads(const Raised& own, const Raised& other = {}) {
  const HANDLE snapshot = ::CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
  if (snapshot == INVALID_HANDLE_VALUE) {
    return false;
  }
  bool raised = false;
  THREADENTRY32 entry = {};
  entry.dwSize = sizeof(entry);
  for (BOOL more = ::Thread32First(snapshot, &entry); more;
       more = ::Thread32Next(snapshot, &entry)) {
    for (const Raised* one : {&own, &other}) {
      if (one->process != 0 && entry.th32OwnerProcessID == one->process &&
          entry.tpBasePri < one->normal) {
        raised |= RaiseToNormal(entry.th32ThreadID, one->process);
      }
    }
  }
  ::CloseHandle(snapshot);
  return raised;
}

DWORD WINAPI KeepRaised(void* network_process) {
  const Raised own = ThisProcess();
  Raised network;
  if (network_process) {
    network = {::GetProcessId(network_process),
               NormalBasePriority(network_process)};
  }
  const ULONGLONG started = ::GetTickCount64();
  while (::GetTickCount64() - started < kLongestQuitMs) {
    RaiseLowThreads(own, network);
    if (!network_process) {
      ::Sleep(kRaiseEveryMs);
    } else if (::WaitForSingleObject(network_process, kRaiseEveryMs) !=
               WAIT_TIMEOUT) {
      ::CloseHandle(network_process);
      network_process = nullptr;
      network = {};
    }
  }
  if (network_process) {
    ::CloseHandle(network_process);
  }
  return 0;
}

}

void RaiseLowThreadsForShutdown() {
  RaiseLowThreads(ThisProcess());
}

void RaiseLowThreadsUntilNoneIsLeft() {
  const Raised own = ThisProcess();
  const ULONGLONG started = ::GetTickCount64();
  while (RaiseLowThreads(own) &&
         ::GetTickCount64() - started < kLongestLastRaiseMs) {
    ::Sleep(1);
  }
}

void KeepThreadsRaisedWhileQuitting(void* network_process) {
  HANDLE kept = nullptr;
  if (!::DuplicateHandle(::GetCurrentProcess(), network_process,
                         ::GetCurrentProcess(), &kept, 0, FALSE,
                         DUPLICATE_SAME_ACCESS)) {
    kept = nullptr;
  }
  const HANDLE thread =
      ::CreateThread(nullptr, 0, &KeepRaised, kept, 0, nullptr);
  if (!thread) {
    if (kept) {
      ::CloseHandle(kept);
    }
    return;
  }
  ::SetThreadPriority(thread, THREAD_PRIORITY_HIGHEST);
  ::CloseHandle(thread);
}

}
