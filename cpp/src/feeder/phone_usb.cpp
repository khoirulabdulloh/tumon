#include "phone_usb.h"

#include <windows.h>

#include <cwchar>
#include <vector>

namespace tumon {

namespace {

bool IsFile(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring Environment(const wchar_t* name) {
    wchar_t value[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(name, value, MAX_PATH);
    return n > 0 && n < MAX_PATH ? std::wstring(value, n) : std::wstring();
}

}  // namespace

std::wstring FindAdb() {
    wchar_t found[MAX_PATH];
    if (SearchPathW(nullptr, L"adb.exe", nullptr, MAX_PATH, found, nullptr) > 0 && IsFile(found)) return found;
    const std::wstring local = Environment(L"LOCALAPPDATA");
    const std::wstring sdks[] = {Environment(L"ANDROID_HOME"), Environment(L"ANDROID_SDK_ROOT"),
                                 local.empty() ? std::wstring() : local + L"\\Android\\Sdk"};
    for (const std::wstring& sdk : sdks) {
        if (sdk.empty()) continue;
        const std::wstring adb = sdk + L"\\platform-tools\\adb.exe";
        if (IsFile(adb)) return adb;
    }
    return std::wstring();
}

UsbForward ForwardPhoneOverUsb(uint16_t port) {
    UsbForward result;
    const std::wstring adb = FindAdb();
    if (adb.empty()) return result;
    result.adbFound = true;

    // adb's output through a pipe. adb may start its server, which can keep the pipe open, so the output is read
    // while waiting for adb itself to end, never until the pipe closes.
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    HANDLE readEnd = nullptr, writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, &inherit, 0)) return result;
    SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);

    std::wstring command = L"\"" + adb + L"\" forward tcp:" + std::to_wstring(port) + L" tcp:" + std::to_wstring(port);
    std::vector<wchar_t> line(command.begin(), command.end());
    line.push_back(L'\0');
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = nullptr;
    startup.hStdOutput = writeEnd;
    startup.hStdError = writeEnd;
    PROCESS_INFORMATION process{};
    const BOOL started = CreateProcessW(adb.c_str(), line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                        nullptr, &startup, &process);
    CloseHandle(writeEnd);
    if (!started) {
        CloseHandle(readEnd);
        return result;
    }

    auto drain = [&] {
        DWORD available = 0;
        while (PeekNamedPipe(readEnd, nullptr, 0, nullptr, &available, nullptr) && available > 0) {
            char chunk[512];
            DWORD got = 0;
            if (!ReadFile(readEnd, chunk, available < sizeof(chunk) ? available : sizeof(chunk), &got, nullptr) ||
                got == 0) {
                break;
            }
            if (result.output.size() < 8192) result.output.append(chunk, got);
        }
    };
    const ULONGLONG until = GetTickCount64() + 20000;
    DWORD waited = WAIT_TIMEOUT;
    while (GetTickCount64() < until) {
        waited = WaitForSingleObject(process.hProcess, 100);
        drain();
        if (waited == WAIT_OBJECT_0) break;
    }
    DWORD exitCode = 1;
    if (waited == WAIT_OBJECT_0) {
        GetExitCodeProcess(process.hProcess, &exitCode);
    } else {
        TerminateProcess(process.hProcess, 1);  // adb hung: treat as a failure
        result.output += "\n(adb did not finish in time)";
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    CloseHandle(readEnd);

    result.outcome = ClassifyAdbForward(static_cast<int>(exitCode), result.output);
    if (result.outcome == AdbOutcome::Ok) {
        result.address = port == kPhoneDefaultPort ? "127.0.0.1" : "127.0.0.1:" + std::to_string(port);
    }
    return result;
}

}  // namespace tumon
