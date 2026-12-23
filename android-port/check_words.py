"""Checks the start screen's texts: each in all six languages, and every letter of them drawn.  usage: check_words.py"""
import glob, os, re, sys
here = os.path.dirname(os.path.abspath(__file__)); S = r'"((?:[^"\\]|\\.)*)"'; read = lambda p: open(os.path.join(here, p), encoding='utf-8').read(); bad = 0
words = read('app/java/nl/sasrt/Words.java'); rows = [re.findall(S, r) for r in re.findall(r'^    \{((?:\s*"(?:[^"\\]|\\.)*",?)+)\s*\}', words, re.M)]; rows = [r for r in rows if r[0] not in ('English', 'Engels', 'Anglais', 'Englisch', 'Inglese', 'Inglés')]
keys = {r[0] for r in rows}; drawn = [{int(l.split()[1]) for l in read('build/menu/' + f).splitlines() if l[:1] == 'g'} for f in ('bold.txt', 'din.txt')]
for r in rows:
    if len(r) != 6 or len({x.count('%s') for x in r}) > 1: print('row', len(r), r[0]); bad += 1
odd = {c for c in ''.join(re.findall(S, words)).replace('\\n', '') if any(ord(c) not in d for d in drawn)} | {c for c in re.sub(r'[>\n\t]', '', read('app/assets/credits.txt')) if ord(c) not in drawn[1]}
if odd: print('not drawn', odd); bad += 1
literals = set()
for f in glob.glob(os.path.join(here, 'app/java/nl/sasrt/*.java')):
    if not f.endswith('Words.java'): literals |= set(re.findall(S, open(f, encoding='utf-8').read()))
    if not f.endswith('Words.java'):
        for m in re.finditer(r'\bsay\(\s*(?:[\w.()]+ \? )?' + S + r'(?:\s*:\s*' + S + ')?', open(f, encoding='utf-8').read()):
            for k in m.groups():
                if k and k not in keys: print('not in the table:', os.path.basename(f), k); bad += 1
for k in keys - literals: print('not used:', k); bad += 1
print(len(rows), 'texts,', bad, 'wrong'); sys.exit(bool(bad))
