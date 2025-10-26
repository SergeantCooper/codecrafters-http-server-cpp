#include <format>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <vector>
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
        size_t prev = 0;
        size_t curr = 0;
        std::vector<std::string> requestData;
        while((curr = request.find("\r\n", prev)) != std::string::npos)
        {
            std::string line = request.substr(prev, curr - prev);

            if(!line.empty())
                requestData.push_back(std::move(line));
            prev = curr+2;
        }

        std::string requestBody;
        if(prev < bytes_read)
            requestBody = std::move(request.substr(prev));
        requestData.push_back(std::move(requestBody));

        std::string requestLine = requestData[0];
        size_t pos = requestLine.find(" ");
        std::string url = requestLine.substr(pos+1, requestLine.find(" ", pos + 1) - (pos + 1));

        std::string response;
        handleEndpoints(url, requestData, response);
        write(client_fd, response.data(), response.size());
    }
}

void handleEndpoints(const std::string &url, const std::vector<std::string>& requestData ,std::string& response)
{
    if(url == "/")
        response = "HTTP/1.1 200 OK\r\n\r\n";
    else if(url.find("/echo/") != std::string::npos)
    {
        std::string urlStr = url.substr(url.rfind("/") + 1);

        response = std::format("HTTP/1.1 200 OK\r\n"
                               "Content-Type: text/plain\r\n"
                               "Content-Length: {}\r\n"
                               "\r\n"
                               "{}", urlStr.size(), urlStr);
    }
    else if(url == "/user-agent")
    {
        std::string userAgent = requestData[2];
        userAgent = userAgent.substr(userAgent.find(" ") + 1);

        response = std::format("HTTP/1.1 200 OK\r\n"
                               "Content-Type: text/plain\r\n"
                               "Content-Length: {}\r\n"
                               "\r\n"
                               "{}", userAgent.size(), userAgent);
    }
    else if(url.find("/files/") != std::string::npos)
    {
        std::string fileName = url.substr(url.rfind("/") + 1);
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
        else
        {
            response = "HTTP/1.1 404 Not Found\r\n\r\n";
        }
    }
    else
    {
        response = "HTTP/1.1 404 Not Found\r\n\r\n";
    }
}
