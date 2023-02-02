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

import statusbar_pb2

class NodeBuilder:
    def __init__(self, node):
        self.node = node
        self.is_child_pending = False

    def child(self, l = None):
        newnode = NodeBuilder(self.node.child_nodes.add())
        if l is not None:
            l(newnode)
            return self
        else:
            return newnode
    
    def get_op_target(self):
        if self.is_child_pending:
            return self.child()
        else:
            return self
    
    def origin(self, x, y):
        target = self.get_op_target()
        target.node.type = statusbar_pb2.GenericBar.Node.ORIGIN
        target.node.origin.x = x
        target.node.origin.y = y
        return target.pending_child()

    def pic(self, graphic_source, name = ""):
        target = self.get_op_target()
        target.node.type = statusbar_pb2.GenericBar.Node.PIC
        target.node.pic.graphic_source = graphic_source
        if(graphic_source == statusbar_pb2.GenericBar.Pic.TEXNAME):
            target.node.pic.texname = name
        if(graphic_source == statusbar_pb2.GenericBar.Pic.INVENTORY_ICON):
            target.node.pic.class_name = name
        return target

    def pic_texname(self, texname):
        return self.pic(statusbar_pb2.GenericBar.Pic.TEXNAME, texname)

    def pic_weapon_icon(self):
        return self.pic(statusbar_pb2.GenericBar.Pic.WEAPON_ICON)

    def pic_face_icon(self):
        return self.pic(statusbar_pb2.GenericBar.Pic.FACE_ICON)

    def digits(self, value_source, digits):
        target = self.get_op_target()
        target.node.type = statusbar_pb2.GenericBar.Node.DIGITS
        target.node.digits.value_source = value_source
        target.node.digits.digits = digits
        return target

    def logical_not(self):
        target = self.get_op_target()
        target.node.type = statusbar_pb2.GenericBar.Node.LOGICAL_NOT
        return target.pending_child()

    def has_key(self, keynum, texname):
        target = self.get_op_target()
        target.node.type = statusbar_pb2.GenericBar.Node.HAS_KEY
        target.node.has_key.keynum = keynum

        target.child().pic_texname(texname)
        return self

    def pending_child(self):
        self.is_child_pending = True
        return self
