#include <cstring>
#include <iostream>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <vector>

int main(int argc, char **argv) {
    // Flush after every std::cout / std::cerr
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;

    // You can use print statements as follows for debugging, they'll be visible when running tests.
    std::cout << "Logs from your program will appear here!\n";

    // TODO: Uncomment the code below to pass the first stage
    //
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
    std::cerr << "Failed to create server socket\n";
    return 1;
    }

    // Since the tester restarts your program quite often, setting SO_REUSEADDR
    // ensures that we don't run into 'Address already in use' errors
    int reuse = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
    std::cerr << "setsockopt failed\n";
    return 1;
    }

    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(4221);

    if (bind(server_fd, (struct sockaddr *) &server_addr, sizeof(server_addr)) != 0) {
    std::cerr << "Failed to bind to port 4221\n";
    return 1;
    }

    int connection_backlog = 5;
    if (listen(server_fd, connection_backlog) != 0) {
    std::cerr << "listen failed\n";
    return 1;
    }

    struct sockaddr_in client_addr;
    int client_addr_len = sizeof(client_addr);

    std::cout << "Waiting for a client to connect...\n";

    std::string request;
    request.resize(4096);

    while(true)
    {
        int client_fd = accept(server_fd, (struct sockaddr *) &client_addr, (socklen_t *) &client_addr_len);
        if(client_fd < 0)
        {
            std::cerr << "accept failed" << std::endl;
        }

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

            if(url == "/")
                response = "HTTP/1.1 200 OK\r\n\r\n";
            else if(url.find("echo") != std::string::npos)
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
            else
            {
                response = "HTTP/1.1 404 Not Found\r\n\r\n";
            }
            write(client_fd, response.data(), response.size());
        }

        close(client_fd);
    }

    close(server_fd);

    return 0;
}
