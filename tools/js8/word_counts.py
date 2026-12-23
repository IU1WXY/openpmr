#!/usr/bin/env python3
"""Word counts for js8_pick.py --freq, "WORD count" a line, from two sources whose licences are stated:
  sentences  Tatoeba's English sentences, CC BY 2.0 FR (https://tatoeba.org/en/downloads):
             word_counts.py sentences eng_sentences.tsv.bz2 > tatoeba.txt
  books      Google Books Ngram Viewer 1-grams, version 20200217, American English, CC BY 3.0
             (https://storage.googleapis.com/books/ngrams/books/datasetsv3.html), the years 1990 to 2019, words seen
             2,000 times or more, a shard at a time from standard input, so nothing big is stored:
             curl -s .../20200217/eng-us/1-00000-of-00014.gz | zcat | word_counts.py books > books-00000.txt
Neither the sources nor the counts are in the repository."""
import bz2
import collections
import re
import sys

WORD = r"[A-Z0-9]+(?:['-][A-Z0-9]+)*"


def sentences(path):
    c = collections.Counter()
    with bz2.open(path, 'rt', encoding='utf-8') as fh:
        for x in fh:
            f = x.rstrip('\n').split('\t')
            if len(f) >= 3:
                c.update(re.findall(WORD, f[2].upper().replace('’', "'")))
    return c


def books(lines, first=1990, least=2000):
    c = collections.Counter()
    ok = re.compile(WORD, re.A | re.I).fullmatch
    for x in lines:
        w, _, rest = x.partition('\t')
        if '_' in w or not ok(w):   # WORD_NOUN and the like count a word again
            continue
        n = sum(int(f.split(',')[1]) for f in rest.rsplit('\t', 30) if int(f[:4]) >= first)   # year,matches,volumes
        if n:
            c[w.upper()] += n
    return {w: n for w, n in c.items() if n >= least}


def main():
    c = sentences(sys.argv[2]) if sys.argv[1] == 'sentences' else books(sys.stdin)
    for w, n in sorted(c.items(), key=lambda x: (-x[1], x[0])):
        print(w, n)


if __name__ == '__main__':
    main()
