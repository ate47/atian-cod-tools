#include <includes_shared.hpp>
#include <utils/io_utils.hpp>
#ifdef ACTS_HAS_IO_UTILS
#define CURL_STRICTER
#define CURL_STATICLIB
#define CURL_DISABLE_DICT
#define CURL_DISABLE_FILE
#define CURL_DISABLE_LDAP
#define CURL_DISABLE_LDAPS
#define CURL_DISABLE_FTP
#define CURL_DISABLE_GOPHER
#define CURL_DISABLE_IMAP
#define CURL_DISABLE_MQTT
#define CURL_DISABLE_POP3
#define CURL_DISABLE_RTSP
#define CURL_DISABLE_SMTP
#define CURL_DISABLE_SMB
#define CURL_DISABLE_TELNET
#define CURL_DISABLE_TFTP
#include <curl/curl.h>
#include <core/actsinfo.hpp>
#include <utils/utils.hpp>

#pragma comment(lib, "wldap32")
#pragma comment(lib, "ws2_32")

namespace utils::io {

    static size_t WriteFunction(char* buffer, size_t size, size_t nmemb, void* userp) {
        std::string& out = *static_cast<std::string*>(userp);

        out.append((char*)buffer, size * nmemb);

        return size * nmemb;
    }

    static size_t WriteFunctionBuff(char* buffer, size_t size, size_t nmemb, void* userp) {
        std::vector<byte>& out = *static_cast<std::vector<byte>*>(userp);

        utils::WriteValue(out, buffer, size * nmemb);

        return size * nmemb;
    }

    static int
    ProgressFunction(void* userp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow) {
        const utils::ProgressListener& progress = *static_cast<const utils::ProgressListener*>(userp);

        if (dltotal > 0) {
            progress((float)((double)dlnow * 100.0 / (double)dltotal));
        }
        return 0;
    }

    static bool DownloadFileImpl(
        const std::string& url, curl_write_callback writeFunc, void* buffer, const utils::ProgressListener& progress
    ) {
        CURL* curl = curl_easy_init();

        if (!curl) {
            throw std::runtime_error("can't init curl");
        }

        utils::CloseEnd ce{ [curl] { curl_easy_cleanup(curl); } };

        curl_easy_setopt(curl, CURLOPT_URL, url.data());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeFunc);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, buffer);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "acts/0.1");
        if (progress) {
            curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, ProgressFunction);
            curl_easy_setopt(curl, CURLOPT_XFERINFODATA, (void*)&progress);
            curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        }

        CURLcode ok = curl_easy_perform(curl);

        if (ok != CURLE_OK) {
            throw std::runtime_error(utils::va("curl error: %s", curl_easy_strerror(ok)));
        }

        long code{};
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);

        if (code >= 200 && code < 300) {
            return true;
        }

        throw std::runtime_error(utils::va("http error: %d", code));
    }

    bool
    DownloadFile(const std::string& url, std::string& buffer, bool append, const utils::ProgressListener& progress) {
        if (!append) {
            buffer.clear();
        }
        return DownloadFileImpl(url, WriteFunction, &buffer, progress);
    }

    bool DownloadFile(
        const std::string& url, std::vector<byte>& buffer, bool append, const utils::ProgressListener& progress
    ) {
        if (!append) {
            buffer.clear();
        }
        return DownloadFileImpl(url, WriteFunctionBuff, &buffer, progress);
    }

} // namespace utils::io
#else // !ACTS_HAS_IO_UTILS

namespace utils::io {

    bool
    DownloadFile(const std::string& url, std::string& buffer, bool append, const utils::ProgressListener& progress) {
        return false;
    }

    bool DownloadFile(
        const std::string& url, std::vector<byte>& buffer, bool append, const utils::ProgressListener& progress
    ) {
        return false;
    }

} // namespace utils::io
#endif