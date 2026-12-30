# Visualizer

This tool replays a trace file: a run of the simulator that was saved with the
`--export-trace` option. To watch the simulation live in your browser, you do not
need this tool. See [Running](../README.md#running) in the main README instead.

The tool opens a window, so run it on **your own computer**, also if you run the
simulator on a server.

## Save a trace

Run the simulator from the top directory of the repository:

```
$ demo/demo --export-trace scenario.xml
```

This saves the run as `export_trace.bin` in the directory that you run the command
from. To use another name, write `--export-trace=myfile.bin`. A trace contains at
most 200 steps and can take up about 100 MB.

**If you ran the simulator on a server**, copy the trace to your own computer. Run
this on your own computer, in the top directory of your copy of the repository.
Change the user, the server and the path to match yours:

```
$ scp -C user@server:1DT116_Assignment/export_trace.bin .
```

## Install the python packages

You only need to do this once. In the `visualizer` directory on your own computer,
create a virtual environment and install the packages in it:

```
$ cd visualizer
$ python3 -m venv venv
$ source venv/bin/activate
(venv) $ pip3 install -r requirements.txt
```

The `(venv)` at the beginning of the command line shows that the virtual
environment is active. In a new terminal, activate it again with
`source venv/bin/activate`.

## Replay the trace

In the `visualizer` directory, with the virtual environment active:

```
(venv) $ python3 visualize_export.py ../export_trace.bin
```

A window opens with buttons at the bottom (Play/Stop, Next, Previous) and a
checkbox to show or hide the heatmap. Use the slider to go to a particular step.
