# 1DT116\_Assignment
Assignment of 1DT116 Low-level Parallel Programming at Uppsala University

## Preparing to run on your machine

(Jump over to the building section if you will be using the machine that we provided)

We will provide instructions to run the codebase on an Ubuntu system.
If you use Windows, you should be able to use WSL2 to achieve the same goal.

### Prerequisite: TinyXML-2

The configuration files of this project are specified in XML. We rely on the TinyXML2 library to read in the configuration files.
If you are on Ubuntu, the following command should install the library for you.

```
# apt install libtinyxml2-dev
```

On MacOS (I use the [brew](https://brew.sh/) package manager) you can run the
following command. It also installs the OpenMP library, which the build needs.

```
$ brew install tinyxml2 libomp
```

### Prerequisite: CUDA

The 2nd (optional) and 4th part of the assignment requires running the code using CUDA. 
This also means that you need to have a Nvidia GPU that is capable of running CUDA.

If this is the case, please go ahead to the [CUDA Installation Guide for Linux](https://docs.nvidia.com/cuda/cuda-installation-guide-linux/) and download and install the CUDA toolkit and the [CUDA drivers](https://docs.nvidia.com/datacenter/tesla/driver-installation-guide/index.html).
I used the [Network Repo Installation for Ubuntu](https://docs.nvidia.com/cuda/cuda-installation-guide-linux/#network-repo-installation-for-ubuntu) approach then followed the common installation instructions (next section that follows). Be sure to read and follow the pre-installation steps.

Make sure to add the CUDA `bin` directory to the PATH. 

I added the following line to a new file called `/etc/profile.d/cuda.sh` (need to use sudo to make this file. Note that your binaries may be located in a different directory).

```
export PATH=$PATH:/usr/local/cuda/bin
```

Also, you need to change the permission of the file.

```
sudo chmod 0644 /etc/profile.d/cuda.sh
```

Try running any of the following commands to check if CUDA is setup properly.

```
$ nvidia-smi # This command should list your GPU
$ nvcc --version # This command should print the version of your cuda compiler
```

You could also check the [post-installation steps](https://docs.nvidia.com/cuda/cuda-installation-guide-linux/#post-installation-actions), which include more detailed instructions on setting the PATH, and try verifying whether our install was successful by running some sample code.

### Optional: Metal (Apple GPUs)

CUDA does not work on Macs. If you have a Mac with an M series chip, you can try to
program its GPU with Metal instead. There is nothing extra to install: `make` already
compiles and links the Metal files on MacOS.

When you run the simulator, it tests whether Metal works. You should see:

```
{1,2,3,4,5} + {10,20,30,40,50} = {11,22,33,44,55}
Metal functionality test succeeded.
```

The code of this test is in `libpedsim/metal_testkernel.cpp`. The option `--metal` selects
the implementation `Ped::METAL`, which does not do anything yet. To add your own code:

* Put it in a new file in `libpedsim` whose name starts with `metal_`, such as
  `metal_tick.cpp`. The makefile finds these files by itself, and skips them on Linux.
* Include `"metal-cpp/Metal.hpp"` only in these files, and not in a header that other
  files use. It needs C++17, and the other files are compiled with C++11.
* In `ped_model.cpp`, put everything that uses your code between `#ifdef USE_METAL` and
  `#endif`, so that the project still compiles on Linux.

## Configure your machine
Whether you are working on MacOS or on Ubuntu, if you have CUDA installed
on your Ubuntu machine, the makefile will need to slightly differ.

The provided `configure.sh` file should take care of this for you. If you are
not using Ubuntu, you may need to slightly modify the `is_ubuntu()` function
in the script to allow your system to be recognized. (Ask ChatGPT for help).

```
$ ./configure.sh
```

This step is required whenever you first clone your repository. (Or if you
install the CUDA framework, you'll need to configure again.)


## Building
Now once you have setup your machine OR you are running on our provided machine, you can start building and running the project.

```
$ make
```

This should build both binaries in `libpedsim` then in `demo`

## Running
If the build is successful, run the simulator using the following command

```
$ demo/demo scenario.xml
```

The simulator prints an address such as `http://localhost:21234`. The number is
your port, and it is normally the same every time. What to do next depends on
where the simulator runs.

**On your own machine:** open the address in your browser.

**On a server:** the address only works on the server itself, so you need an ssh
tunnel. Run the following command in a terminal on *your own computer*, with the
port that the simulator printed, and the user and server that you normally log
in with. Then open the address in the browser on your own computer.

```
$ ssh -C -L 21234:localhost:21234 user@server
```

You can leave the tunnel open while you change, rebuild and rerun your code.
(If you use VS Code connected to the server, it usually sets up the tunnel for
you.)

### In the browser

* The browser asks for the steps one by one. The simulation waits while you
  pause it or while the page is not visible.
* Drag the timeline to go back to earlier steps. The red curve shows how many
  agents share a cell with another agent. These agents are drawn in red.
* Turn on *Heatmap* once you have implemented it (Assignment 4). It is available
  for the steps computed after you turned it on.
* Reload the page after you restarted the simulator. Reloading while it runs
  clears the earlier steps.
* The simulator exits after the last step (`--max-steps`, 1000 by default). The
  page keeps all steps until you close or reload it.

The browser decides how fast the simulation runs (at most 60 steps per second),
so do not use this mode to measure performance. Use `--timing-mode` for that.

If the simulator could not open the port, another simulation of yours is probably
still running. Stop it, or choose another port with `--web=PORT` (and use that
port for the tunnel too).

### Other modes

Run `demo/demo --help` to see all options. With `--export-trace` you can save a
run to a file and replay it later, see [visualizer/README.md](visualizer/README.md).
