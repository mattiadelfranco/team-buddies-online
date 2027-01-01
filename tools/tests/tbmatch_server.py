"""The match server (server/tbmatch.cpp) as the tests start it."""
import os
import socket
import subprocess

TRIES = 5


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def start(test, exe, pass_key_file, pick_port=free_port, countries_file=""):
    """Starts the server for a test, which stops it at its end, and returns its port once it listens.

    Another test may take the free port before the server does: the server then ends at once, and gets another port."""
    env = dict(os.environ, TBMATCH_PASS_KEY_FILE=pass_key_file, TBMATCH_COUNTRIES_FILE=countries_file)
    for _ in range(TRIES):
        port = pick_port()
        server = subprocess.Popen([exe, "--port", str(port), "--bind", "127.0.0.1"], env=env, stdout=subprocess.PIPE)
        test.addCleanup(server.stdout.close)
        test.addCleanup(server.wait)
        test.addCleanup(server.kill)
        for line in server.stdout:  # it ends when the server does
            if b"listening" in line:
                return port
    raise AssertionError("tbmatch ended before it listened, %d times (the last code: %s)" % (TRIES, server.wait()))
