# Hardware-free checks

On Linux, run this from the repository root with a C++11 compiler (g++ by default) and Python 3 installed.

```sh
sh tests/run.sh
```

The runner builds the sketch twice using simulated Arduino pins and a virtual clock. It exercises both `digitalRead` and `GPI`, checking bench faults, command expiry, pin release, timing failures and simulated responses. Temporary executables are removed on exit.

The Python tests feed sample USB records to the watcher and simulate Windows Plug and Play events, including a failed hub query. They use only the standard library.

A passing run confirms the modeled software behavior only. It cannot verify wiring, electrical limits, ESP8266 timing, Windows driver behavior or an actual FM-1 recovery.
