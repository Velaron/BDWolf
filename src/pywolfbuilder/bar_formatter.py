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

class BarFormatter:
    def __init__(self):
        self.indent = 0

    def get_indent_str(self):
        return " " * (self.indent * 4)

    def do_print(self, msg):
        indent = self.get_indent_str()
        print(indent + msg.replace("\n", "\n" + indent))

    def nest(self, sublevel = True):
        if sublevel:
            self.do_print("{")
            self.indent += 1
        else:
            self.indent -= 1
            self.do_print("}")

    def append_field(self, msg, name, fields, l = lambda x:x):
        fields.append((name, l(getattr(msg, name))))

    def append_quoted_field(self, msg, name, fields, l = lambda x:x):
        enquote = lambda x: '"{}"'.format(x)
        fields.append((name, enquote(l(getattr(msg, name)))))

    def print_fields(self, fields):
        for field in fields:
            name, value = field
            self.do_print('{name} = {value};'.format(name=name, value=value))

    def print_digits(self, digits):
        fields = []
        self.append_quoted_field(digits, 'value_source', fields,\
                                 statusbar_pb2.GenericBar.Digits.ValueSource.Name)
        self.append_field(digits, 'digits', fields)
        self.print_fields(fields)

    def print_origin(self, origin):
        fields = []
        self.append_field(origin, 'x', fields)
        self.append_field(origin, 'y', fields)
        self.print_fields(fields)

    def print_pic(self, pic):
        fields = []
        self.append_quoted_field(pic, 'graphic_source', fields,\
                                 statusbar_pb2.GenericBar.Pic.GraphicSource.Name)
        if pic.graphic_source == statusbar_pb2.GenericBar.Pic.TEXNAME:
            self.append_quoted_field(pic, 'texname', fields)
        elif pic.graphic_source == statusbar_pb2.GenericBar.Pic.INVENTORY_ICON:
            self.append_quoted_field(pic, 'class_name', fields)
        self.print_fields(fields)

    def print_has_key(self, has_key):
        fields = []
        self.append_field(has_key, 'keynum', fields)
        self.print_fields(fields)

    def print_logical_not(self, logical_not):
        pass

    def print_node(self, node, nodenum):
        type_str = statusbar_pb2.GenericBar.Node.Type.Name(node.type).lower()
        self.do_print("{type} {nodenum}".format(type=type_str,nodenum=nodenum))
        self.nest(sublevel=True)
        printer = getattr(self, 'print_{type}'.format(type=type_str))
        printer(getattr(node, type_str))
        self.nest(sublevel=False)

    def print_bar(self, bar):
        nodenum = 1
        nodes = []
        node_rels_arr = []
        self.get_nodes(bar.generic_bar.top_node, 1, nodes, node_rels_arr)
        self.do_print('nodes')
        self.nest(sublevel=True)
        for node in nodes:
            if nodenum != 1:
                self.do_print('')
            self.print_node(node, nodenum)
            nodenum += 1
        self.nest(sublevel=False)

        self.do_print('')
        self.do_print('links')
        self.nest(sublevel=True)
        self.do_print(str(node_rels_arr))
        self.nest(sublevel=False)

    def get_nodes(self, node, nodenum, node_arr, node_rels_arr):
        node_arr.append(node)
        i = nodenum + 1
        for child in node.child_nodes:
            rel = (nodenum, i)
            node_rels_arr.append(rel)
            i += self.get_nodes(child, i, node_arr, node_rels_arr)
        return i - nodenum
