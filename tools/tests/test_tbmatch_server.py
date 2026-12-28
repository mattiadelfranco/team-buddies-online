"""The tests' own start of the match server when the port they picked is already taken."""
import os
import socket
import subprocess
import tempfile
import unittest

import tbmatch_server
from test_tbmatch_history import CXX, KEY, ROOT


@unittest.skipUnless(CXX and os.name == "posix" and os.uname().sysname == "Linux", "tbmatch is built on Linux")
class ServerStart(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.exe = os.path.join(folder.name, "tbmatch")
        self.key = os.path.join(folder.name, "pass.key")
        subprocess.run([CXX, "-std=c++17", os.path.join(ROOT, "server", "tbmatch.cpp"), "-o", self.exe], check=True)
        with open(self.key, "w") as f:
            f.write(KEY.hex())
        taken = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.addCleanup(taken.close)
        taken.bind(("127.0.0.1", 0))
        self.taken_port = taken.getsockname()[1]

    def test_another_port_when_the_first_is_taken(self):
        ports = iter([self.taken_port, tbmatch_server.free_port()])
        self.assertNotEqual(tbmatch_server.start(self, self.exe, self.key, lambda: next(ports)), self.taken_port)

    def test_a_clear_error_when_none_is_free(self):
        with self.assertRaisesRegex(AssertionError, "before it listened"):
            tbmatch_server.start(self, self.exe, self.key, lambda: self.taken_port)


if __name__ == "__main__":
    unittest.main()
