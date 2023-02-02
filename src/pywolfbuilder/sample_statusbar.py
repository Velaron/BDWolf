#!/usr/bin/env python
# -*- coding: utf-8 -*-

"""
PyWolfBuilder for LZWolf
Copyright (C) 2023  Linux Wolf

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
"""

"""
This is a sample statusbar builder for LZWolf. It is part of the larger
PyWolfBuilder tool-suite written in Python.
"""

import statusbar_pb2
import sys
from statusbar_builder import NodeBuilder
from bar_formatter import BarFormatter

top = NodeBuilder(statusbar_pb2.GenericBar.Node())

top.origin(0, 160).pic_texname("STBAR")

# health
top.origin(168, 16). \
		digits(statusbar_pb2.GenericBar.Digits.HEALTH, 3)

# ammo and weapon
top.origin(208, 16). \
		digits(statusbar_pb2.GenericBar.Digits.AMMO_PRIMARY, 3)

top.origin(256, 8).pic_weapon_icon()

# score
top.origin(48, 16). \
		digits(statusbar_pb2.GenericBar.Digits.SCORE, 6)

# lives
top.origin(112, 16). \
		digits(statusbar_pb2.GenericBar.Digits.LIVES, 1)

# floor
top.origin(16, 16). \
		digits(statusbar_pb2.GenericBar.Digits.FLOOR_NUMBER, 2)

# gold key
key_origin = top.origin(240, 4)
key_origin.has_key(0, "STKEYS1")
key_origin.logical_not().has_key(0, "STKEYS0")

# silver key
key_origin = top.origin(240, 20)
key_origin.has_key(1, "STKEYS2")
key_origin.logical_not().has_key(1, "STKEYS0")

# bj face
top.origin(136, 4).pic_face_icon()

bar = statusbar_pb2.Bar()
bar.type = statusbar_pb2.Bar.GENERIC
bar.generic_bar.top_node.CopyFrom(top.node)

#print bar.__str__()

formatter = BarFormatter()
formatter.print_bar(bar)

if len(sys.argv) <= 1:
    print('no arguments passed')
    sys.exit()

f = open(sys.argv[1], "wb")
f.write(bar.SerializeToString())
f.close()
