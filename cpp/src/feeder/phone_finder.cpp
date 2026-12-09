#include "phone_finder.h"

#include <windows.h>
#include <windns.h>

#include <algorithm>
#include <mutex>
#include <set>

#include "phone_protocol.h"

namespace tumon {

namespace {

std::string Utf8(const wchar_t* w) {
    if (!w || !*w) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(n > 0 ? n : 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), n, nullptr, nullptr);
    out.resize(strlen(out.c_str()));
    return out;
}

std::wstring Wide(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring out(static_cast<size_t>(n > 0 ? n : 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), n);
    out.resize(wcslen(out.c_str()));
    return out;
}

// The callbacks can come after a cancel; their context lives on the heap and is freed only once Windows has said
// it is finished with it (deliberately kept if it never says so).
struct Browse {
    std::mutex lock;
    std::set<std::wstring> instances;  // guarded by lock
    HANDLE ended = nullptr;            // set by the last callback (the one for the cancel)
};

VOID WINAPI OnBrowse(DWORD status, PVOID context, PDNS_RECORD records) {
    auto* browse = static_cast<Browse*>(context);
    if (status == ERROR_SUCCESS) {
        std::lock_guard<std::mutex> hold(browse->lock);
        for (PDNS_RECORD r = records; r; r = r->pNext) {
            if (r->wType == DNS_TYPE_PTR && r->Data.PTR.pNameHost) browse->instances.insert(r->Data.PTR.pNameHost);
        }
    }
    if (records) DnsRecordListFree(records, DnsFreeRecordList);
    if (status != ERROR_SUCCESS) SetEvent(browse->ended);
}

struct Resolve {
    HANDLE done = nullptr;
    FoundPhone phone;
    bool found = false;
};

VOID WINAPI OnResolve(DWORD status, PVOID context, PDNS_SERVICE_INSTANCE instance) {
    auto* resolve = static_cast<Resolve*>(context);
    if (status == ERROR_SUCCESS && instance && instance->ip4Address && instance->wPort) {
        const BYTE* ip = reinterpret_cast<const BYTE*>(instance->ip4Address);  // network order
        char text[32];
        sprintf_s(text, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
        resolve->phone.address = text;
        if (instance->wPort != kPhoneDefaultPort) resolve->phone.address += ":" + std::to_string(instance->wPort);
        resolve->found = true;
    }
    if (instance) DnsServiceFreeInstance(instance);
    SetEvent(resolve->done);
}

}  // namespace

std::vector<FoundPhone> FindPhones(int milliseconds) {
    std::vector<FoundPhone> phones;
    auto* browse = new Browse;
    browse->ended = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!browse->ended) {
        delete browse;
        return phones;
    }
    const std::wstring query = Wide(std::string(kPhoneServiceType) + ".local");
    DNS_SERVICE_BROWSE_REQUEST request{};
    request.Version = DNS_QUERY_REQUEST_VERSION1;
    request.InterfaceIndex = 0;  // every network
    request.QueryName = query.c_str();
    request.pBrowseCallback = OnBrowse;
    request.pQueryContext = browse;
    DNS_SERVICE_CANCEL cancel{};
    if (DnsServiceBrowse(&request, &cancel) != DNS_REQUEST_PENDING) {
        CloseHandle(browse->ended);
        delete browse;
        return phones;
    }
    Sleep(static_cast<DWORD>(std::max(milliseconds, 500)));
    DnsServiceBrowseCancel(&cancel);
    const bool ended = WaitForSingleObject(browse->ended, 2000) == WAIT_OBJECT_0;

    std::set<std::wstring> instances;
    {
        std::lock_guard<std::mutex> hold(browse->lock);
        instances = browse->instances;
    }
    if (ended) {
        CloseHandle(browse->ended);
        delete browse;
    }
    std::set<std::string> seen;
    for (const std::wstring& instance : instances) {
        const std::string name = PhoneNameFromInstance(Utf8(instance.c_str()));
        if (name.empty()) continue;
        auto* resolve = new Resolve;
        resolve->done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!resolve->done) {
            delete resolve;
            continue;
        }
        std::wstring queryName = instance;
        DNS_SERVICE_RESOLVE_REQUEST lookup{};
        lookup.Version = DNS_QUERY_REQUEST_VERSION1;
        lookup.InterfaceIndex = 0;
        lookup.QueryName = queryName.data();
        lookup.pResolveCompletionCallback = OnResolve;
        lookup.pQueryContext = resolve;
        DNS_SERVICE_CANCEL stopLookup{};
        bool finished = true;
        if (DnsServiceResolve(&lookup, &stopLookup) == DNS_REQUEST_PENDING &&
            WaitForSingleObject(resolve->done, 2000) != WAIT_OBJECT_0) {
            DnsServiceResolveCancel(&stopLookup);
            finished = WaitForSingleObject(resolve->done, 1000) == WAIT_OBJECT_0;  // the callback comes, with an error
        }
        if (finished && resolve->found && seen.insert(resolve->phone.address).second) {
            resolve->phone.name = name;
            phones.push_back(resolve->phone);
        }
        if (finished) {
            CloseHandle(resolve->done);
            delete resolve;
        }
    }
    std::sort(phones.begin(), phones.end(), [](const FoundPhone& a, const FoundPhone& b) { return a.name < b.name; });
    return phones;
}

}  // namespace tumon
