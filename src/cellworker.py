"""Runs only inside the private cell filesystem created by CellRunner."""
import json
import os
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
for line in channel:
    request = json.loads(line)
    try:
        status = execute(request, namespace)
    except BaseException:
        traceback.print_exc()
        status = 1
    sys.stderr.flush()
    sys.stdout.flush()
    print(request["marker"] + str(status), flush=True)
    if not request["shared"]:
        break
