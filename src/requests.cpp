#include <format>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <fstream>

#include "requests.hpp"

void handleRequest(const int client_fd)
{
    std::string request;
    request.resize(4096);

    int bytes_read = recv(client_fd, request.data(), request.size()-1, 0);

    if(bytes_read > 0)
    {
        request[bytes_read] = 0;
        HTTPRequest http_request = HTTPRequest().parse(request);
        std::string response = "HTTP/1.1 404 Not Found\r\n\r\n";
        handleEndpoints(http_request, response);
        write(client_fd, response.data(), response.size());
    }
}

void handleEndpoints(const HTTPRequest& request , std::string& response)
{
    const std::string& target = request.target;

    if(request.method == "GET")
    {
        if(target == "/")
            response = "HTTP/1.1 200 OK\r\n\r\n";
        else if(target.find("/echo/") != std::string::npos)
        {
            std::string echoStr = target.substr(target.rfind("/") + 1);

            response = std::format("HTTP/1.1 200 OK\r\n"
                                   "Content-Type: text/plain\r\n"
                                   "Content-Length: {}\r\n"
                                   "\r\n"
                                   "{}", echoStr.size(), echoStr);
        }
        else if(target == "/user-agent")
        {
            const std::string& userAgent = request.user_agent;

            response = std::format("HTTP/1.1 200 OK\r\n"
                                   "Content-Type: text/plain\r\n"
                                   "Content-Length: {}\r\n"
                                   "\r\n"
                                   "{}", userAgent.size(), userAgent);
        }
        else if(target.find("/files/") != std::string::npos)
        {
            std::string fileName = target.substr(target.rfind("/") + 1);
            std::ifstream file(fileName, std::ios::ate);
            if(file.is_open())
            {
                size_t fileSize = file.tellg();
                file.seekg(0, std::ios::beg);
                std::string fileData;
                fileData.resize(fileSize);
                file.read(fileData.data(), fileSize);
                response = std::format("HTTP/1.1 200 OK\r\n"
                                       "Content-Type: application/octet-stream\r\n"
                                       "Content-Length: {}\r\n"
                                       "\r\n"
                                       "{}", fileSize, fileData);
            }
        }
    }
    else if(request.method == "POST")
    {
        if(target.find("/files/") != std::string::npos)
        {
            if(request.content_type == "application/octet-stream")
            {
                std::string fileName = target.substr(target.rfind("/") + 1);
                std::ofstream file(fileName);
                file.write(request.requestBody.data(), request.requestBody.size());
                response = "HTTP/1.1 201 Created\r\n\r\n";
            }
        }
    }
}

HTTPRequest HTTPRequest::parse(const std::string &request)
{
    HTTPRequest http_request;
    http_request.method = request.substr(0, request.find(' '));

    size_t target_start = http_request.method.size() + 1;
    size_t target_end = request.find(' ', target_start);
    http_request.target = request.substr(target_start, target_end - target_start);

    size_t version_start = target_end + 1;
    size_t version_end = request.find("\r\n", version_start);
    http_request.version = request.substr(version_start, version_end - version_start);

    size_t pos = version_end + 2;
    while (pos < request.size()) {
        size_t line_end = request.find("\r\n", pos);
        if (line_end == std::string::npos) break;

        std::string header_line = request.substr(pos, line_end - pos);
        if (header_line.find("Host: ") == 0) {
            http_request.host = header_line.substr(6);
        } else if (header_line.find("User-Agent: ") == 0) {
            http_request.user_agent = header_line.substr(12);
        } else if (header_line.find("Accept: ") == 0) {
            http_request.accept = header_line.substr(8);
        }
        else if(header_line.find("Content-Type: ") == 0)
        {
            http_request.content_type = header_line.substr(14);
        }
        else if(header_line.find("Content-Length: ") == 0)
        {
            http_request.content_length = stoi(header_line.substr(16));
        }

        pos = line_end + 2;
    }

    if(pos < request.size())
        http_request.requestBody = request.substr(pos, http_request.content_length);

    return http_request;
}
