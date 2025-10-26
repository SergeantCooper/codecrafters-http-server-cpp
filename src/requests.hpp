#pragma once

#include <string>

struct HTTPRequest {
    std::string method;
    std::string target;
    std::string version;

    std::string host;
    std::string user_agent;
    std::string accept;
    std::string content_type;
    size_t content_length;

    std::string requestBody;

    HTTPRequest parse(const std::string &request);
};
void handleRequest(const int client_fd);
void handleEndpoints(const HTTPRequest& request , std::string& response);
