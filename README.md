# lawi — law inference engine (< 50 MB, whole system)

One relation store built from Wikipedia (`store.wrs`, 38.5 MB) plus a 35 KB C engine. The engine has no skills built in.
Each skill is taught by a small text **law add-on** (`addons/*.law`). An add-on names a few categories and holds lanes of
machine-authored integer expressions (written by integer program synthesis, each one checked on all 1,024 inputs).

```
cc -O2 -fwrapv -o lawi lawi.c
printf 'ASK\tborough\tCamden Town\n' | ./lawi store.wrs addons/*.law
# London Borough of Camden  [path: Camden Town -borough-> London Borough of Camden; code 407]
```

For `ASK skill X`, the engine collects X's candidates: the pages X links to and the pages named in X's infobox. It gives
every candidate the same 10-bit relation code (in infobox, links back, in the skill's categories, shares a category, link-count
band, ...), then asks the skill's law which candidates pass. If exactly one passes, it prints that candidate and the path.
Otherwise it prints `DONT_KNOW`. A skill with no add-on also gets `DONT_KNOW`.

## Add-on format
```
skill borough
cat Category:Districts of London
split 3
lane 0 (x & 1)
```
For code `c`, the law value is `lane[c >> split]` evaluated with `x = c & ((1 << split) - 1)`. A missing lane means 0.

## Results (held-out pages, split by crc32 of the page name; tune on even, test on odd)

| skills | law add-ons right / wrong / DONT_KNOW | hand rule* right / wrong | most-common answer |
|---|---|---|---|
| country, language, genre, developer, party, director | 393 / 37 / 274 (91%) | 307 / 6 | 170 |
| publisher, city, region, distributor, conflict, borough | 348 / 3 / 116 (99%) | 281 / 0 | 77 |

\*Hand rule: answer only when exactly one candidate is both in the infobox and in the skill's categories (same categories as the add-on).

Few-shot results on the first six skills (law vs hand rule, right/wrong):
- 10 examples per skill: law 158/58, hand rule 233/5
- 25 examples: law 270/38, hand rule 245/5
- 50 examples: law 318/49, hand rule 285/6

With fewer than about 25 examples, the hand rule is the better choice.

Weak spots:
- On the first six skills the law answers more questions, but it is less precise than the hand rule.
- `language` is the worst skill: 22 of the law's 37 wrong answers come from it.
- `conflict` had only 9 examples, so its add-on says `DONT_KNOW` to everything.

Speed and size: about 20 µs per question, 40 MB peak memory. The whole system (store + engine + add-ons) is 38.5 MB.
Bad input gives `DONT_KNOW` and never a crash. The engine is clean under ASan and UBSan.

Reproduce: `python3 test.py` (first six skills) and `SKILLS=data/skills_new.json python3 test.py` (new skills).
`skills.py` rebuilds the example sets from the store.

## License
- Code (`lawi.c`, `wr_laws.h`, `*.py`): MIT.
- `store.wrs` and `data/`: derived from Wikipedia text (enwik9), so they are under CC BY-SA 3.0.
