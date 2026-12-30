import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import check_font_chars as fonts


class Characters(unittest.TestCase):
    def test_a_sign_no_font_has_is_refused(self):
        bad = fonts.missing([("page.cpp", 'text(L"\\u2715 Choose");\n')], set(range(0x20, 0x100)))
        self.assertEqual(len(bad), 1)
        self.assertIn("page.cpp:1: U+2715", bad[0])

    def test_letters_the_fonts_have_pass(self):
        src = 'W(L"Level", L"Livello pi\u00f9 su", L"M\\u00E1s")\n// L"\\u2715" in a comment\nconst char* s = "\\xE2\\x9C\\x95";\n'
        self.assertEqual(fonts.missing([("words.inc", src)], set(range(0x20, 0x100))), [])

    def test_icons_and_arrows_are_not_letters(self):
        self.assertEqual(fonts.missing([("a.cpp", 'L"\\uE768 \\u2190"\n')], set(range(0x20, 0x7F))), [])

    def test_the_launcher_fonts_have_their_text(self):
        have = fonts.characters(os.path.join(fonts.ROOT, "launcher", "fonts", "Signika-Regular.ttf"))
        self.assertIn(ord("A"), have)
        self.assertIn(0xE8, have)
        self.assertNotIn(0x2715, have)
        self.assertEqual(fonts.main(), 0)


if __name__ == "__main__":
    unittest.main()
