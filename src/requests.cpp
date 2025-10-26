#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <fstream>
#include <algorithm>
#include <sstream>
#include <zlib.h>

#include "requests.hpp"

static int compressZlib(const std::vector<byte> &source, std::vector<byte> &destination)
{
    z_stream stream{};
    stream.next_in = const_cast<Bytef *>(source.data());
    stream.avail_in = source.size();

    int ret = deflateInit2(&stream,
                           Z_BEST_COMPRESSION, // Compression level
                           Z_DEFLATED,
                           15 + 16,            // 15 = windowBits, +16 = GZIP format
                           8,                  // Memory level
                           Z_DEFAULT_STRATEGY);

    if (ret != Z_OK)
        return ret;

    // Reserve initial space
    destination.clear();
    destination.resize(16384);

    do {
        // If we run out of space, extend the buffer
        if (stream.total_out >= destination.size())
            destination.resize(destination.size() * 2);

        stream.next_out = destination.data() + stream.total_out;
        stream.avail_out = destination.size() - stream.total_out;

        ret = deflate(&stream, stream.avail_in ? Z_NO_FLUSH : Z_FINISH);
    } while (ret == Z_OK);

    if (ret != Z_STREAM_END) {
        deflateEnd(&stream);
        return Z_BUF_ERROR;
    }

    destination.resize(stream.total_out); // Trim to actual size
    deflateEnd(&stream);
    return Z_OK;
}

bool handleRequest(const int client_fd)
{
    std::string request;
    request.resize(4096);

    int bytes_read = recv(client_fd, request.data(), request.size()-1, 0);

    if (bytes_read <= 0)
    {
        return false;
    }

    request[bytes_read] = 0;
    HTTPRequest http_request = HTTPRequest().parse(request);
    std::string response = "HTTP/1.1 404 Not Found\r\n\r\n";
    handleEndpoints(http_request, response);
    write(client_fd, response.data(), response.size());

    if(http_request.connection == "close")
        return false;

    return true;
}

void handleEndpoints(const HTTPRequest& request , std::string& response)
{
    const std::string& target = request.target;

    bool gzipCompressed = false;
    bool closeConnection = request.connection == "close";

    for(const auto& schemes : request.content_encodings)
    {
        if(schemes == "gzip")
        {
            gzipCompressed = true;
            break;
        }
    }

    if(request.method == "GET")
    {
        if(target == "/")
        {
            response = "HTTP/1.1 200 OK\r\n\r\n";
            if(closeConnection)
                response += "Connection: close\r\n";
        }
        else if(target.find("/echo/") != std::string::npos)
        {
            std::string echoStr = target.substr(target.rfind("/") + 1);

            response = "HTTP/1.1 200 OK\r\n"
                       "Content-Type: text/plain\r\n";

            if(gzipCompressed)
            {
                std::vector<byte> source(echoStr.begin(), echoStr.end());
                std::vector<byte> compressed;
                compressZlib(source, compressed);

                response += "Content-Encoding: " + std::string("gzip") + std::string("\r\n");
                response += "Content-Length: " + std::to_string(compressed.size()) + "\r\n";

                if(closeConnection)
                    response += "Connection: close\r\n";

                response += "\r\n";
                response += std::string(reinterpret_cast<char*>(compressed.data()), compressed.size());
            }
            else
            {
                response += "Content-Length: " + std::to_string(echoStr.size()) + "\r\n";
                if(closeConnection)
                    response += "Connection: close\r\n";
                response += "\r\n";
                response += echoStr;
            }
        }
        else if(target == "/user-agent")
        {
            const std::string& userAgent = request.user_agent;

            response = "HTTP/1.1 200 OK\r\n"
                       "Content-Type: text/plain\r\n";

            if(gzipCompressed)
            {
                std::vector<byte> source(userAgent.begin(), userAgent.end());
                std::vector<byte> compressed;
                compressZlib(source, compressed);

                response += "Content-Encoding: " + std::string("gzip") + std::string("\r\n");
                response += "Content-Length: " + std::to_string(compressed.size()) + "\r\n";
                if(closeConnection)
                    response += "Connection: close\r\n";
                response += "\r\n";
                response += std::string(reinterpret_cast<char*>(compressed.data()), compressed.size());
            }
            else
            {
                response += "Content-Length: " + std::to_string(userAgent.size()) + "\r\n";
                if(closeConnection)
                    response += "Connection: close\r\n";
                response += "\r\n";
                response += userAgent;
            }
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

                response = "HTTP/1.1 200 OK\r\n"
                           "Content-Type: application/octet-stream\r\n";

                if(gzipCompressed)
                {
                    std::vector<byte> source(fileData.begin(), fileData.end());
                    std::vector<byte> compressed;
                    compressZlib(source, compressed);

                    response += "Content-Encoding: " + std::string("gzip") + std::string("\r\n");
                    response += "Content-Length: " + std::to_string(compressed.size()) + "\r\n";
                    if(closeConnection)
                        response += "Connection: close\r\n";
                    response += "\r\n";
                    response += std::string(reinterpret_cast<char*>(compressed.data()), compressed.size());
                }
                else
                {
                    response += "Content-Length: " + std::to_string(fileSize) + "\r\n";
                    if(closeConnection)
                        response += "Connection: close\r\n";
                    response += "\r\n";
                    response += fileData;
                }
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
                if(closeConnection)
                    response += "Connection: close\r\n";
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
        else if(header_line.find("Accept-Encoding: ") == 0)
        {
            std::string encodings = header_line.substr(17);
            std::string cleaned_encodings;
            std::ranges::remove_copy(encodings, std::back_inserter(cleaned_encodings), ' ');
            std::stringstream ss(cleaned_encodings);
            std::string elem;
            while(std::getline(ss, elem, ','))
            {
                http_request.content_encodings.push_back(std::move(elem));
            }
        }
        else if(header_line.find("Connection: ") == 0)
        {
            http_request.connection = header_line.substr(12);
        }

        pos = line_end + 2;
    }

    if(pos < request.size())
        http_request.requestBody = request.substr(pos, http_request.content_length);

    return http_request;
}
