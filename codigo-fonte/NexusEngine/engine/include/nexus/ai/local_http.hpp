#pragma once
#include <string>

namespace nexus {

struct LocalHttpResponse {
    bool ok{false};
    int statusCode{0};
    std::string body;
    std::string error;
};

// Zero-dependency HTTP client for connecting to local open-source LLM servers
// such as Ollama (http://127.0.0.1:11434/api/generate). Fails cleanly when offline.
LocalHttpResponse localHttpPostJson(const std::string& host, int port,
                                    const std::string& path, const std::string& jsonBody,
                                    int timeoutSeconds = 2);

} // namespace nexus
