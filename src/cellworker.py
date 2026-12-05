"""Runs only inside the private cell filesystem created by CellRunner."""
import json
import os
import queue
import signal
import tempfile
import threading
import shutil
import subprocess
import sys
import traceback
from pathlib import Path

# File name, compiler command (when needed), execution command.
LANGUAGES = {
    "Python": ("cell.py", [], ["python3", "-u", "cell.py"]),
    "JavaScript": ("cell.js", [], ["node", "--max-old-space-size=128", "cell.js"]),
    "Bash": ("cell.sh", [], ["bash", "cell.sh"]),
    "C": ("cell.c", ["gcc", "cell.c", "-o", "cell"], ["./cell"]),
    "C++": ("cell.cpp", ["g++", "-std=c++20", "cell.cpp", "-o", "cell"], ["./cell"]),
    "Rust": ("cell.rs", ["rustc", "cell.rs", "-o", "cell"], ["./cell"]),
    # The source launcher compiles and runs the first top-level class.
    "Java": ("Main.java", [], ["java", "-Xmx128m", "-XX:+UseSerialGC", "-XX:ActiveProcessorCount=2",
                                "-XX:CompressedClassSpaceSize=32m", "-XX:ReservedCodeCacheSize=32m", "Main.java"]),
}


def execute(request, namespace):
    source = request["code"]
    if request["shared"]:
        exec(compile(source, "<komórka>", "exec"), namespace)
        return 0
    filename, compiler, command = LANGUAGES[request["language"]]
    Path(filename).write_text(source, encoding="utf-8")
    for args in (compiler, command):
        if not args:
            continue
        if not shutil.which(args[0]):
            print("Brak narzędzia: " + args[0], file=sys.stderr)
            return 127
        status = subprocess.run(args, stdin=subprocess.DEVNULL).returncode
        if status:
            if args is compiler:
                print("Błąd kompilacji", file=sys.stderr)
            return status
    return 0


namespace = {"__name__": "__main__"}
channel = sys.stdin
sys.stdin = open(os.devnull)
requests = queue.SimpleQueue()
cancelled = set()
active = None
completed = None
main_thread = threading.get_ident()
workspace = os.getcwd()


def read_requests():
    for line in channel:
        request = json.loads(line)
        if "cancel" in request:
            marker = request["cancel"]
            if marker == completed:
                continue
            cancelled.add(marker)
            if marker == active:
                signal.pthread_kill(main_thread, signal.SIGINT)
        else:
            requests.put(request)
    requests.put(None)


def interrupt(signum, frame):
    if active in cancelled:
        raise KeyboardInterrupt


signal.signal(signal.SIGINT, interrupt)
threading.Thread(target=read_requests, daemon=True).start()
while (request := requests.get()) is not None:
    marker = request["marker"]
    try:
        # A run owns its scratch directory. The shared namespace lives outside it.
        with tempfile.TemporaryDirectory(dir=workspace) as scratch:
            try:
                os.chdir(scratch)
                active = marker
                if marker in cancelled:
                    raise KeyboardInterrupt
                status = execute(request, namespace)
            finally:
                active = None
                os.chdir(workspace)
    except KeyboardInterrupt:
        status = 130
    except BaseException:
        traceback.print_exc()
        status = 1
    completed = marker
    cancelled.discard(marker)
    sys.stderr.flush()
    sys.stdout.flush()
    print(marker + str(status), flush=True)
    if not request["shared"]:
        break
