#include "update_check.h"

#include <windows.h>

#include <winhttp.h>

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <memory>

namespace tumon {

namespace {

constexpr int kTimeout = 5000;          // milliseconds for each step
constexpr int kLargest = 1024 * 1024;   // an answer is a few kilobytes
constexpr wchar_t kHost[] = L"api.github.com";
constexpr wchar_t kPath[] = L"/repos/khoirulabdulloh/tumon/releases/latest";

struct CloseInternet {
    void operator()(void* handle) const { WinHttpCloseHandle(handle); }
};
using Internet = std::unique_ptr<void, CloseInternet>;

bool Download(QByteArray* body) {
    Internet session(WinHttpOpen(L"Tumon", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                 WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) return false;
    WinHttpSetTimeouts(session.get(), kTimeout, kTimeout, kTimeout, kTimeout);
    Internet connection(WinHttpConnect(session.get(), kHost, INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!connection) return false;
    Internet request(WinHttpOpenRequest(connection.get(), L"GET", kPath, nullptr, WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!request) return false;
    if (!WinHttpSendRequest(request.get(), L"Accept: application/vnd.github+json", static_cast<DWORD>(-1),
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.get(), nullptr)) {
        return false;
    }
    DWORD status = 0, size = sizeof(status);
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX) ||
        status != 200) {
        return false;
    }
    for (;;) {
        char buffer[4096];
        DWORD read = 0;
        if (!WinHttpReadData(request.get(), buffer, sizeof(buffer), &read)) return false;
        if (read == 0) return true;
        if (body->size() + static_cast<int>(read) > kLargest) return false;
        body->append(buffer, static_cast<int>(read));
    }
}

}  // namespace

bool FetchLatestVersion(Version* latest) {
    QByteArray body;
    if (!Download(&body)) return false;
    const QString tag = QJsonDocument::fromJson(body).object().value("tag_name").toString();
    return ParseVersion(tag.toStdString(), latest);
}

std::wstring ReleasePage(const Version& version) {
    const std::string number = ToString(version);
    return L"https://github.com/khoirulabdulloh/tumon/releases/tag/v" + std::wstring(number.begin(), number.end());
}

}  // namespace tumon
