"""Tests of tools/check_arch.py: for each kind of rule, a tree that keeps it and one that breaks it, and the
baseline (a known violation passes, a stale entry fails). Run: python3 -m unittest discover -s tools/tests"""
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import check_arch  # noqa: E402

POLICY = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "arch_policy.json")


def tree(files):
    """a temporary checkout holding files {path: text}"""
    d = tempfile.TemporaryDirectory()
    for rel, text in files.items():
        path = os.path.join(d.name, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)
    return d


def policy(rule_id, baseline=None):
    with open(POLICY, encoding="utf-8") as f:
        p = json.load(f)
    return {"rules": [r for r in p["rules"] if r["id"] == rule_id], "baseline": baseline or {}}


class Includes(unittest.TestCase):
    def test_server_with_its_protocol_header_passes(self):
        with tree({"server/tbmatch.cpp": '#include "tbmatch_proto.h"\n', "server/tbmatch_proto.h": ""}) as d:
            self.assertEqual(check_arch.run(d, policy("server-alone"))[0], [])

    def test_server_including_the_runtime_fails(self):
        with tree({"server/tbmatch.cpp": '#include "../game/console/psx.h"\n', "game/console/psx.h": ""}) as d:
            failures = check_arch.run(d, policy("server-alone"))[0]
            self.assertEqual(failures, ["server-alone  server/tbmatch.cpp: game/console/psx.h"])

    def test_launcher_reaching_past_shared_fails(self):
        files = {"launcher/pages/app.cpp": '#include "shared/settings.h"\n#include "game/console/psx.h"\n',
                 "shared/settings.h": '#include "keys.h"\n', "shared/keys.h": "", "game/console/psx.h": ""}
        with tree(files) as d:
            self.assertEqual(check_arch.run(d, policy("launcher"))[0],
                             ["launcher  launcher/pages/app.cpp: game/console/psx.h"])


class GuardedHeaders(unittest.TestCase):
    def test_guarded_windows_header_passes(self):
        src = "#ifdef _WIN32\n#include <windows.h>\n#else\n#include <unistd.h>\n#endif\n"
        with tree({"shared/files.h": src}) as d:
            self.assertEqual(check_arch.run(d, policy("windows-headers"))[0], [])

    def test_bare_or_else_branch_windows_header_fails(self):
        src = "#include <winsock2.h>\n#ifndef _WIN32\n#include <unistd.h>\n#else\n#include <windows.h>\n#endif\n" \
              "#if !defined(_WIN32)\n#include <d3d11.h>\n#endif\n"
        with tree({"game/online/netplay.cpp": src}) as d:
            self.assertEqual(check_arch.run(d, policy("windows-headers"))[0],
                             ["windows-headers  game/online/netplay.cpp: <winsock2.h>",
                              "windows-headers  game/online/netplay.cpp: <d3d11.h>"])

    def test_windows_only_file_is_exempt(self):
        with tree({"game/platform/windows/platform.cpp": "#include <windows.h>\n"}) as d:
            self.assertEqual(check_arch.run(d, policy("windows-headers"))[0], [])


class Addresses(unittest.TestCase):
    SRC = ("const u32 A = ra(0x800CF392u); // 0x800CF392 in a comment\n"
           "const u32 SCRATCH = 0x8000A000u; u32 mask = 0x80000000u;\n"
           "u32 b = r32(0x8001020C);\n")

    def test_inactive_without_region_h(self):
        with tree({"game/console/cdrom.cpp": self.SRC}) as d:
            failures, known, inactive = check_arch.run(d, policy("game-addresses"))
            self.assertEqual((failures, inactive), ([], ["game-addresses"]))

    def test_bare_game_address_fails(self):
        with tree({"game/recompiled/region.h": "", "game/console/cdrom.cpp": self.SRC}) as d:
            self.assertEqual(check_arch.run(d, policy("game-addresses"))[0],
                             ["game-addresses  game/console/cdrom.cpp: 0x8001020C"])

    def test_baseline_passes_and_stale_baseline_fails(self):
        known = {"game-addresses": ["game/console/cdrom.cpp: 0x8001020C"]}
        stale = {"game-addresses": ["game/console/cdrom.cpp: 0x8001020C", "game/gone.cpp: 0x80012345"]}
        with tree({"game/recompiled/region.h": "", "game/console/cdrom.cpp": self.SRC}) as d:
            self.assertEqual(check_arch.run(d, policy("game-addresses", known))[0], [])
            self.assertEqual(check_arch.run(d, policy("game-addresses", stale))[0],
                             ["game-addresses  baseline entry no longer found, remove it: game/gone.cpp: 0x80012345"])


class Forbidden(unittest.TestCase):
    INSTEAD = " - a page does not read the mouse: use ui::clicked (or a widget made from it), ui::hovered, ui::held, ui::scroll_area"

    def test_page_that_uses_the_widgets_passes(self):
        src = ('if (ui::clicked(ID_PLAY, r) || in.enter) play(); // not in.pressed\n'
               'if (hovered(r)) tip("in.mx"); float y = ui::scroll_area(view, h, s_scroll, 40) + plugin.down + main.wheel;\n')
        with tree({"launcher/pages/new_page.cpp": src, "launcher/ui/ui.cpp": "if (in.pressed) s_active = id;\n"}) as d:
            self.assertEqual(check_arch.run(d, policy("pages-no-mouse"))[0], [])

    def test_page_reading_the_mouse_fails_and_is_told_what_to_use(self):
        src = "if (in.pressed && r.in(in.mx, ui::in.my)) play();\nif (ui::in.pressed) stop(); s_scroll -= in.wheel * 40;\n"
        with tree({"launcher/pages/new_page.cpp": src}) as d:
            self.assertEqual(check_arch.run(d, policy("pages-no-mouse"))[0],
                             ["pages-no-mouse  launcher/pages/new_page.cpp: %s%s" % (what, self.INSTEAD)
                              for what in ("in.mx x1", "in.my x1", "in.pressed x2", "in.wheel x1")])

    def test_baseline_passes_and_one_more_use_fails(self):
        known = {"pages-no-mouse": ["launcher/pages/app.cpp: in.mx x1"]}
        with tree({"launcher/pages/app.cpp": "ui::in.mx = 1;\n"}) as d:
            self.assertEqual(check_arch.run(d, policy("pages-no-mouse", known))[0], [])
        with tree({"launcher/pages/app.cpp": "ui::in.mx = 1;\nfloat x = in.mx;\n"}) as d:
            self.assertEqual(check_arch.run(d, policy("pages-no-mouse", known))[0],
                             ["pages-no-mouse  launcher/pages/app.cpp: in.mx x2" + self.INSTEAD,
                              "pages-no-mouse  baseline entry no longer found, remove it: launcher/pages/app.cpp: in.mx x1"])

    def test_the_repository_keeps_its_policy(self):
        with open(POLICY, encoding="utf-8") as f:
            p = json.load(f)
        root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
        self.assertEqual(check_arch.run(root, policy("pages-no-mouse", p["baseline"]))[0], [])


if __name__ == "__main__":
    unittest.main()
