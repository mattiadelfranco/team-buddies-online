import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
from one_header import one_header  # noqa: E402


class OneHeader(unittest.TestCase):
    def test_each_header_once_and_before_what_uses_it(self):
        files = {
            "game/all.h": '#pragma once\n#include "game/a.h"\n#include "game/b.h"',
            "game/a.h": '#pragma once\n#include "game/base.h"\nint a();',
            "game/b.h": '#pragma once\n#include "game/base.h"\n#include "game/a.h"\nint b();',
            "game/base.h": "#pragma once\n#include <cstdint>\nint base();",
        }
        with tempfile.TemporaryDirectory() as root:
            os.mkdir(os.path.join(root, "game"))
            for name, text in files.items():
                with open(os.path.join(root, name), "w", encoding="utf-8") as f:
                    f.write(text)
            self.assertEqual(one_header("game/all.h", root), ["#include <cstdint>", "int base();", "int a();", "int b();"])


if __name__ == "__main__":
    unittest.main()
