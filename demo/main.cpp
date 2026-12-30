///////////////////////////////////////////////////
// Low Level Parallel Programming 2017.
//
// The main starting point for the crowd simulation.
//

#include "ped_model.h"
#include "ParseScenario.h"
#include "Simulation.h"
#include "TimingSimulation.h"
#include "ExportSimulation.h"
#include "WebSimulation.h"

#include <iostream>
#include <chrono>

#include <stdlib.h>
#include <unistd.h>
#include <getopt.h>


void print_usage(char *command) {
    printf("Usage: %s [--web[=port]|--timing-mode|--export-trace[=export_trace.bin]] [--max-steps=100] [--help] [--cuda|--metal|--simd|--omp|--pthread|--seq] [scenario filename]\n", command);
    printf("The modes of execution are:\n");
    printf("\t the --web mode (default if no argument is provided): where you watch the simulation live in your web browser, also if it runs on a server.\n");
    printf("\t the --export-trace mode: where the agent movement are stored in a trace file and can be visualized by a separate python tool.\n");
    printf("\t the --timing-mode: the mode where no visualization is done and can be used to measure the performance of your implementation/optimization\n");
    printf("\nIf you need visualization, please try using the --web mode, or the --export-trace mode to replay it later. You can even copy the trace file to your computer and locally run the python visualizer. (You'll need to fork the assignment repository on your local machine too.)\n");
}

int main(int argc, char*argv[]) {
    bool timing_mode = false;
    bool export_trace = false;
    int web_port = WebSimulation::defaultPort();
    std::string scenefile = std::string("scenario.xml");
    int max_steps = 1000;
    Ped::IMPLEMENTATION implementation_to_test = Ped::SEQ;
    std::string export_trace_file = "";

    // Parsing the command line arguments. Feel free to add your own
    // configurations.
    while (1) {
        static struct option long_options[] = {
            {"timing-mode", no_argument, NULL, 't'},
            {"export-trace", optional_argument, NULL, 'e'},
            {"web", optional_argument, NULL, 'w'},
            {"max-steps", required_argument, NULL, 'm'},
            {"help", no_argument, NULL, 'h'},
            {"cuda", no_argument, NULL, 'c'},
            {"metal", no_argument, NULL, 'g'},
            {"simd", no_argument, NULL, 's'},
            {"omp", no_argument, NULL, 'o'},
            {"pthread", no_argument, NULL, 'p'},
            {"seq", no_argument, NULL, 'q'},
            {0, 0, 0, 0}  // End of options
        };

        int option_index = 0;
        int long_opt = getopt_long(argc, argv, "", long_options, &option_index);

        if (long_opt == -1) {
            break;  // No more long options
        }

        switch (long_opt) {
            case 't':
                // Handle --timing-mode
                std::cout << "Option --timing-mode activated\n";
                timing_mode = true;
                export_trace = false;
                break;
            case 'e':
                // Handle --export-trace
                export_trace = true;
                if (optarg != NULL) {
                    // If an argument is provided, set it as the export filename
                    export_trace_file = optarg;
                } else {
                    // If no argument is provided, use a default filename
                    export_trace_file = "export_trace.bin";
                }
                std::cout << "Option --export-trace set to: " << export_trace_file << std::endl;
                break;
            case 'w':
                // Handle --web (the default mode)
                timing_mode = false;
                export_trace = false;
                if (optarg != NULL) {
                    try {
                        std::size_t parsed_characters = 0;
                        std::string port_argument(optarg);
                        web_port = std::stoi(port_argument, &parsed_characters);
                        if (parsed_characters != port_argument.size() ||
                            web_port < 1 || web_port > 65535) {
                            throw std::out_of_range("invalid web port");
                        }
                    } catch (const std::exception&) {
                        std::cerr << "Invalid --web port: expected an integer from 1 to 65535.\n";
                        print_usage(argv[0]);
                        return 1;
                    }
                }
                std::cout << "Option --web activated\n";
                break;
            case 'h':
                // Handle --help
                print_usage(argv[0]);
                exit(0);
                break;
            case 'c':
                // Handle --cuda
                std::cout << "Option --cuda activated\n";
                implementation_to_test = Ped::CUDA;
                break;
            case 'g':
                // Handle --metal
                std::cout << "Option --metal activated\n";
                implementation_to_test = Ped::METAL;
                break;
            case 's':
                // Handle --simd
                std::cout << "Option --simd activated\n";
                implementation_to_test = Ped::VECTOR;
                break;
            case 'o':
                // Handle --omp
                std::cout << "Option --omp activated\n";
                implementation_to_test = Ped::OMP;
                break;
            case 'p':
                // Handle --pthread
                std::cout << "Option --pthread activated\n";
                implementation_to_test = Ped::PTHREAD;
                break;
            case 'q':
                // Handle --seq
                std::cout << "Option --seq activated\n";
                implementation_to_test = Ped::SEQ;
                break;
            case 'm':
                // Handle --max-steps with a numerical argument
                max_steps = std::stoi(optarg);  // Convert the argument to an integer
                std::cout << "Option --max-steps set to: " << max_steps << std::endl;
                break;
            default:
                // Handle unknown long options
                print_usage(argv[0]);
                exit(1);
        }
    }

    // Check if there is a filename argument (after all options)
    if (optind < argc) {
        scenefile = argv[optind];  // Set scenefile to the provided filename
    }

    if (export_trace) {
        if (max_steps > 200) {
            std::cout << "Reducing the maximum number of steps to 200 for the tracing run." << std::endl;
            std::cout << "The trace files can become really large!" << std::endl;
            max_steps = 200;
        }
    }

    { // This scope is for the purpose of removing false memory leak positives

        // Timing version
        // Runs the chosen implementation once, without visualization. To get a speedup,
        // compare the time with that of another run, for example with --seq.
        if (timing_mode) {
            Ped::Model model;
            ParseScenario parser(scenefile);
            model.setup(parser.getAgents(), parser.getWaypoints(), implementation_to_test);
            Simulation *simulation = new TimingSimulation(model, max_steps);

            auto start = std::chrono::steady_clock::now();
            simulation->runSimulation();
            std::chrono::duration<double, std::milli> duration = std::chrono::steady_clock::now() - start;
            double fps = simulation->getTickCount() / duration.count() * 1000.0;
            cout << "Time: " << duration.count() << " milliseconds, " << fps << " Frames Per Second." << std::endl;

            delete simulation;
        } else if (export_trace) {
                Ped::Model model;
                ParseScenario parser(scenefile);
                model.setup(parser.getAgents(), parser.getWaypoints(), implementation_to_test);

                Simulation *simulation = new ExportSimulation(model, max_steps, export_trace_file);

                std::cout << "Running Export Tracer...\n";
                auto start = std::chrono::steady_clock::now();
                simulation->runSimulation();
                auto duration_target = std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now() - start);
                float fps = ((float)simulation->getTickCount()) / ((float)duration_target.count())*1000.0;
                cout << "Time: " << duration_target.count() << " milliseconds, " << fps << " Frames Per Second." << std::endl;

                delete simulation;
        } else {
            // Live version, shown in a web browser
            Ped::Model model;
            ParseScenario parser(scenefile);
            model.setup(parser.getAgents(), parser.getWaypoints(), implementation_to_test);

            // The viewer page is in the web directory next to this executable
            std::string executable = argv[0];
            std::string page = executable.substr(0, executable.rfind('/') + 1) + "web/index.html";

            Simulation *simulation = new WebSimulation(model, max_steps, web_port, page);
            simulation->runSimulation();
            cout << "Finished after " << simulation->getTickCount() << " steps." << std::endl;

            delete simulation;
        }
    }

    cout << "Done" << endl;
    return 0;
}
