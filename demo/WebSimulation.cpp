#include "WebSimulation.h"

#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <vector>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

namespace {
    // The visible part of the world is 160x120 cells.
    const int HEATMAP_COLUMNS = 160 * CELLSIZE;
    const int HEATMAP_ROWS = 120 * CELLSIZE;

    const size_t MAX_REQUEST_SIZE = 64 * 1024;

    // Appends a number in the machine's byte order, which is little endian on
    // every platform this assignment runs on (x86-64, ARM64).
    template <typename T>
    void append(std::string &out, T value) {
        out.append(reinterpret_cast<const char*>(&value), sizeof(value));
    }

    bool sendAll(int client, const std::string &data) {
        size_t sent = 0;
        while (sent < data.size()) {
            ssize_t n = send(client, data.data() + sent, data.size() - sent, 0);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return false;
            sent += n;
        }
        return true;
    }

    bool sendResponse(int client, const char *status, const char *type, const std::string &body) {
        std::ostringstream response;
        response << "HTTP/1.1 " << status << "\r\n"
            << "Content-Type: " << type << "\r\n"
            << "Content-Length: " << body.size() << "\r\n"
            << "Cache-Control: no-store\r\n\r\n"
            << body;
        return sendAll(client, response.str());
    }
}

int WebSimulation::defaultPort()
{
    return 20000 + getuid() % 10000;
}

WebSimulation::WebSimulation(Ped::Model &model_, int maxSteps, int port_, const std::string &pageFilename)
    : Simulation(model_, maxSteps), port(port_), listener(-1), finished(false)
{
    std::ifstream file(pageFilename.c_str(), std::ios::binary);
    if (!file) {
        std::cerr << "Could not open the viewer page " << pageFilename << std::endl;
        exit(1);
    }
    std::ostringstream contents;
    contents << file.rdbuf();
    page = contents.str();

    // Closing the browser must not kill the simulation.
    signal(SIGPIPE, SIG_IGN);

    // Only listen on the loopback address: not reachable from the network.
    sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);

    int yes = 1;
    listener = socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (listener < 0
            || ::bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0
            || listen(listener, 16) < 0) {
        std::cerr << "Could not open port " << port << ": " << strerror(errno) << std::endl
            << "Is another simulation still running? Stop it, or choose another port with --web=PORT" << std::endl;
        exit(1);
    }
}

WebSimulation::~WebSimulation()
{
    close(listener);
}

void WebSimulation::runSimulation()
{
    const std::string url = "http://localhost:" + std::to_string(port) + "/";
    std::string link = url;
    if (isatty(STDOUT_FILENO)) {
        // Escape codes that make the terminal show the address as a link
        link = "\033]8;;" + url + "\033\\" + url + "\033]8;;\033\\";
    }

    std::cout << "\nOpen this address in your browser:\n"
        << "    " << link << "\n"
        << "If this is a server, first run this on your own computer (and keep it open):\n"
        << "    ssh -C -L " << port << ":localhost:" << port << " user@server\n"
        << "Press Ctrl+C to quit.\n" << std::endl;

    // The open connections, and what we have received of their next request.
    // Browsers open several connections and may leave some of them unused.
    std::map<int, std::string> clients;

    while (!finished) {
        std::vector<pollfd> sockets;
        sockets.push_back(pollfd{listener, POLLIN, 0});
        for (const auto &client : clients) {
            sockets.push_back(pollfd{client.first, POLLIN, 0});
        }
        if (poll(sockets.data(), sockets.size(), -1) < 0) {
            if (errno == EINTR) continue;
            perror("poll");
            break;
        }

        for (size_t i = 1; i < sockets.size() && !finished; i++) {
            if (sockets[i].revents == 0) continue;
            int client = sockets[i].fd;
            std::string &received = clients[client];

            char buffer[4096];
            ssize_t n = recv(client, buffer, sizeof(buffer), 0);
            if (n < 0 && errno == EINTR) continue;
            bool ok = n > 0;
            if (ok) received.append(buffer, n);

            size_t end;
            while (ok && !finished && (end = received.find("\r\n\r\n")) != std::string::npos) {
                ok = handleRequest(client, received.substr(0, end));
                received.erase(0, end + 4);
            }
            if (!ok || received.size() > MAX_REQUEST_SIZE) {
                close(client);
                clients.erase(client);
            }
        }

        if (sockets[0].revents != 0) {
            int client = accept(listener, NULL, NULL);
            if (client >= 0) {
                int yes = 1;
                setsockopt(client, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes));
                timeval timeout = {30, 0}; // give up on a browser that stopped reading
                setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
                clients[client] = "";
            }
        }
    }

    for (const auto &client : clients) {
        close(client.first);
    }
}

// Returns false if the connection should be closed.
bool WebSimulation::handleRequest(int client, const std::string &request)
{
    const std::string line = request.substr(0, request.find("\r\n"));
    int step;

    if (line.compare(0, 6, "GET / ") == 0) {
        return sendResponse(client, "200 OK", "text/html; charset=utf-8", page);
    }
    if (sscanf(line.c_str(), "GET /step/%d", &step) == 1) {
        if (step > tickCounter && tickCounter < maxSimulationSteps) {
            tickCounter++;
            model.tick();
        }
        bool withHeatmap = line.find("/heatmap ") != std::string::npos;
        bool ok = sendResponse(client, "200 OK", "application/octet-stream", serializeFrame(withHeatmap));
        finished = ok && tickCounter >= maxSimulationSteps;
        return ok;
    }
    return sendResponse(client, "404 Not Found", "text/plain", "Not found\n");
}

std::string WebSimulation::serializeFrame(bool withHeatmap) const
{
    const std::vector<Ped::Tagent*> &agents = model.getAgents();

    std::string frame;
    append<uint32_t>(frame, tickCounter);
    append<uint32_t>(frame, maxSimulationSteps);
    append<uint32_t>(frame, agents.size());
    append<uint16_t>(frame, withHeatmap ? HEATMAP_COLUMNS : 0);
    append<uint16_t>(frame, withHeatmap ? HEATMAP_ROWS : 0);
    for (const auto &agent : agents) {
        append<int16_t>(frame, agent->getX());
        append<int16_t>(frame, agent->getY());
    }
    if (withHeatmap) {
        serializeHeatmap(frame);
    }
    return frame;
}

// Most of the heatmap is empty, so runs of zeros are replaced by their length.
void WebSimulation::serializeHeatmap(std::string &out) const
{
    const int* const* heatmap = model.getHeatmap();
    const int pixels = HEATMAP_ROWS * HEATMAP_COLUMNS;
    const int maxRun = UINT16_MAX;

    // Only the alpha channel differs between pixels.
    std::string alpha(pixels, 0);
    for (int i = 0; i < pixels; i++) {
        alpha[i] = (heatmap[i / HEATMAP_COLUMNS][i % HEATMAP_COLUMNS] >> 24) & 0xFF;
    }

    int pos = 0;
    while (pos < pixels) {
        const int zeros = pos;
        while (pos < pixels && pos - zeros < maxRun && alpha[pos] == 0) pos++;
        const int values = pos;
        while (pos < pixels && pos - values < maxRun && alpha[pos] != 0) pos++;

        append<uint16_t>(out, values - zeros);
        append<uint16_t>(out, pos - values);
        out.append(alpha, values, pos - values);
    }
}
