#pragma once

#include <string>
#include <vector>

void handleRequest(const int client_fd);
void handleEndpoints(const std::string &url, const std::vector<std::string>& requestData ,std::string& response);
