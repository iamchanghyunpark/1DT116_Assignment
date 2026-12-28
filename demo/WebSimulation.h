#ifndef _web_simulation_h_
#define _web_simulation_h_

#include "Simulation.h"
#include <string>

// Shows the simulation in a web browser, on this computer or (through an ssh
// tunnel) on another one. This is a tiny web server with two kinds of pages:
//
//   GET /                   the viewer (web/index.html)
//   GET /step/N             the agent positions, as a binary frame
//   GET /step/N/heatmap     the same, including the heatmap
//
// The browser sets the pace: the model only ticks when the browser asks for a
// step that has not been computed yet. The reply is always the newest step.
//
// Frame format (little endian):
//   uint32   step
//   uint32   max_steps
//   uint32   num_agents
//   uint16   heatmap width, height    0, 0 if there is no heatmap
//   int16[2] x, y                     per agent
//   heatmap segments, covering the heatmap row by row until the end:
//     uint16  number of zero (transparent) pixels
//     uint16  number of pixels that follow
//     uint8[] alpha values of those pixels
class WebSimulation : public Simulation {
    public:
        WebSimulation(Ped::Model &model, int maxSteps, int port,
                const std::string &pageFilename);
        WebSimulation() = delete;
        ~WebSimulation();

        // Returns when the last step has been sent to the browser.
        void runSimulation();

        // A port that differs between the users of a shared server.
        static int defaultPort();
    protected:
        int port;
        int listener;     // the socket that accepts new connections
        std::string page; // contents of the viewer page
        bool finished;

        bool handleRequest(int client, const std::string &request);
        std::string serializeFrame(bool withHeatmap) const;
        void serializeHeatmap(std::string &out) const;
};
#endif
