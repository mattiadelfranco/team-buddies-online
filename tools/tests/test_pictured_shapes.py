"""tools/pictured_shapes.py: a shape's corners and ways, and the table that the game has."""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import pictured_shapes
from shapes import pictured


class PicturedShapes(unittest.TestCase):
    def test_a_square_that_looks_up(self):
        square = [((0, 0, 0), (0, 63)), ((0, 0, 100), (0, 0)), ((100, 0, 100), (63, 0)), ((100, 0, 0), (63, 63))]
        corners, faces = pictured_shapes.mesh_of([square])
        self.assertEqual({way for _, way in corners}, {(0, 4096, 0)})
        numbers, dots = faces[0]
        self.assertEqual([corners[n][0] for n in numbers], [square[i][0] for i in (0, 3, 1, 2)])
        self.assertEqual(dots, [square[i][1] for i in (0, 3, 1, 2)])

    def test_a_triangle_goes_around_the_other_way(self):
        corners, faces = pictured_shapes.mesh_of([[((0, 0, 0), (0, 0)), ((0, 0, 100), (0, 9)), ((100, 0, 0), (9, 0))]])
        self.assertEqual([corners[n][0] for n in faces[0][0]], [(0, 0, 0), (100, 0, 0), (0, 0, 100)])

    def test_the_table_is_what_the_shapes_say(self):
        with open(pictured_shapes.TABLE, encoding="utf-8") as f:
            self.assertEqual(f.read(), pictured_shapes.table(pictured.SHAPES))


if __name__ == "__main__":
    unittest.main()
