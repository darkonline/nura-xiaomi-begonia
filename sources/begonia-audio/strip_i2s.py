#!/usr/bin/env python3
# Remove I2S6..9 and TINY_CONN support from the mt8192-derived dai-i2s driver
# (MT6785 has no I2S6..9, AFE_TINY_CONN*, AFE_CONN54..57).
import re, sys
BAD = re.compile(r'I2S[6-9]|i2s[6-9]|TINYCONN|tinyconn|TINY_CONN|I2S_[6-9]\b|MCK_[6-9]|I2S[6-9]_MCK')

def split_top(body):
    """split initializer body into top-level elements (keep separators)"""
    out, depth, cur, i = [], 0, '', 0
    instr = False
    while i < len(body):
        c = body[i]
        if c == '"' and body[i-1] != '\\':
            instr = not instr
        if not instr:
            if c in '({[': depth += 1
            elif c in ')}]': depth -= 1
            elif c == ',' and depth == 0:
                out.append(cur + ','); cur = ''; i += 1; continue
        cur += c; i += 1
    if cur.strip(): out.append(cur)
    return out

def filter_arrays(s):
    res, pos = '', 0
    for m in re.finditer(r'(\[\w*\]\s*=\s*\{\n)', s):
        pass
    # handle "= {\n" ... "\n};" top-level initializers
    pat = re.compile(r'(=\s*\{\n)(.*?)(\n\};)', re.S)
    def rep(m):
        elems = split_top(m.group(2))
        keep = [e for e in elems if not BAD.search(e)]
        return m.group(1) + ''.join(keep) + m.group(3)
    return pat.sub(rep, s)

def drop_decls(s):
    # drop top-level declarations/functions whose header line names a bad symbol
    lines = s.split('\n'); out = []; i = 0
    while i < len(lines):
        l = lines[i]
        if (l.startswith('static ') or l.startswith('#define ')) and BAD.search(l):
            if l.startswith('#define'):
                i += 1; continue
            # skip until end of declaration: line ending with ';' at depth 0 or closing '}'
            depth = 0; j = i
            while True:
                depth += lines[j].count('{') - lines[j].count('}')
                end = lines[j].rstrip()
                if depth <= 0 and (end.endswith(';') or end == '}'):
                    break
                j += 1
            i = j + 1
            if i < len(lines) and lines[i] == '': i += 1
            continue
        out.append(l); i += 1
    return '\n'.join(out)

def drop_else_if(s):
    s = re.sub(r'\telse if \(strncmp\(name, "I2S[6-9]", 4\) == 0\)\n\t\treturn MT6785_DAI_I2S_[6-9];\n', '', s)
    s = re.sub(r'\tDAI_I2S[6-9],\n', '', s)
    return s

p = sys.argv[1]
s = open(p).read()
s = drop_else_if(s)
s = drop_decls(s)
s = filter_arrays(s)
open(p, 'w').write(s)
