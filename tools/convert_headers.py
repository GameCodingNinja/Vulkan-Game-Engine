#!/usr/bin/env python3
# Convert /****** star-box headers, and //****** /*! Doxygen headers, to the
# // header style.
# Usage: convert_headers.py FILE...
import re
import sys

OPEN = re.compile(r'^(\s*)//?\*{5,}\s*$')
CLOSE = re.compile(r'^\s*\*+/\s*$')
# Known keys, mapped to the new name; file-header keys get two spaces before the value
KEYS = {
    'file name': ('FILE', 2),
    'description': ('DESC', 2),
    'desc': ('DESC', 1),
    'decs': ('DESC', 1),
    'class': ('CLASS', 1),
    'ret': ('RET', 1),
    'return': ('RET', 1),
    'param': ('PARAM', 1),
    'parm': ('PARAM', 1),
    'note': ('NOTE', 1),
}
KEY = re.compile(r'^\s*(' + '|'.join(KEYS) + r')\s*:\s*(.*)$', re.I)
# Doxygen commands. \brief is a file header's DESC when the block has a \file.
DOXY = {
    'file': ('FILE', 2),
    'brief': ('DESC', 1),
    'param': ('PARAM', 1),
    'return': ('RET', 1),
}
DOXY_KEY = re.compile(r'^\s*\\(' + '|'.join(DOXY) + r')\s+(.*)$')


def field(text, file_header):
    # Return (name, gap, match) for a header field line, or None
    result = None
    m = KEY.match(text)
    if m:
        result = KEYS[m.group(1).lower()] + (m,)
    else:
        m = DOXY_KEY.match(text)
        if m:
            name, gap = DOXY[m.group(1)]
            if name == 'DESC' and file_header:
                gap = 2
            result = (name, gap, m)
    return result


def convert_block(indent, body):
    out = [indent + '//']
    cont = indent + '//  '
    # Column where the field's text starts in the old header. Continuation
    # lines indented two or more spaces past it keep the extra indent.
    col = None
    texts = [re.sub(r'^\s*\*', '', raw).rstrip().expandtabs(4) for raw in body]
    file_header = any(re.match(r'^\s*\\file\s', t) for t in texts)
    for text in texts:
        f = field(text, file_header)
        if f:
            name, gap, m = f
            prefix = f'{indent}//  {name}:' + ' ' * gap
            out.append(prefix + m.group(2).strip())
            cont = indent + '//' + ' ' * (len(prefix) - len(indent) - 2)
            col = m.start(2)
        elif text.strip():
            lead = len(text) - len(text.lstrip())
            extra = lead - col if col is not None and lead - col >= 2 else 0
            out.append(cont + ' ' * extra + text.strip())
    out.append(indent + '//')
    return out


def convert(path):
    lines = open(path).read().split('\n')
    out = []
    i = 0
    count = 0
    while i < len(lines):
        m = OPEN.match(lines[i])
        end = None
        if m:
            start = i + 1
            # Doxygen headers open with //***** then /*!
            if start < len(lines) and lines[start].strip() == '/*!':
                start += 1
            j = start
            while j < len(lines) and lines[j].lstrip().startswith('*') and not CLOSE.match(lines[j]):
                j += 1
            if j < len(lines) and CLOSE.match(lines[j]):
                end = j
        if end is not None:
            # Keep two headers that touch from running together
            if out and out[-1].strip() == '//':
                out.append('')
            out.extend(convert_block(m.group(1), lines[start:end]))
            count += 1
            i = end + 1
        else:
            out.append(lines[i])
            i += 1
    open(path, 'w').write('\n'.join(out))
    print(f'{path}: {count} headers')


for p in sys.argv[1:]:
    convert(p)
