#pragma once

#include <string>
#include <vector>

using byte = unsigned char;

struct HTTPRequest {
    std::string method;
    std::string target;
    std::string version;

    std::string host;
    std::string user_agent;
    std::string accept;
    std::string content_type;
    std::vector<std::string> content_encodings;
    size_t content_length;
    std::string connection;

    std::string requestBody;

    HTTPRequest parse(const std::string &request);
};
bool handleRequest(const int client_fd);
void handleEndpoints(const HTTPRequest& request , std::string& response);
