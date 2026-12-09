# The SFZ instrument catalogue

`data/sfz-catalog.json` lists the free SFZ instruments Ritournelle offers to download. It is made here, by hand
for the choices and by script for what can be measured, and checked before it is written.

## Files

- `source.json`: the choices. Which repositories, which of their programs (.sfz files), the name and family of
  each, the author, the licence as read in the repository's LICENSE, the credit for CC-BY. Also what was left out
  and why (`excluded`).
- `sfzcheck.cpp`: loads each .sfz as Ritournelle plays it (Synth: FluidSynth and sfizz, off line), counts its
  regions, finds a note that sounds and measures its level against the General MIDI piano (same note, velocity
  100). One line per file in `check.tsv`.
- `make_catalog.py`: writes `data/sfz-catalog.json` from both, adding for each instrument the commit it is pinned
  to, its download (GitHub's zip of that commit), its installed size, its number of files and a hash of its
  content. It refuses an instrument whose licence does not allow sharing and commercial use (never "NC"), whose
  program is missing or failed its check, or whose sound files git changes when checking them out.

## The content hash

SHA-256 of the sorted lines `path NUL sha256-of-the-file LF` over every file of the commit (`.git` aside).
Ritournelle computes the same after unpacking: a zip GitHub rebuilds with other bytes still matches, a changed
or missing file never does. GitHub's zip is made by `git archive`, which applies the repository's
`.gitattributes`: a `* text eol=crlf` rule damages WAV samples there (karoryfer.black-and-green-guitars), hence
the check of the sound files against what the repository stores.

## Making it again

```sh
# 1. Clones, one per repository, named "<owner>.<repo>"
mkdir clones && cd clones
for r in $(python3 -c "import json;print(' '.join(i['repo'] for i in json.load(open('../source.json'))['instruments']))"); do
  git clone --depth 1 "https://github.com/$r" "${r/\//.}"
done
cd ..
# 2. The check (sfzcheck is built with Ritournelle's audio core: see the comment at its top), on every .sfz
find clones -mindepth 2 -maxdepth 3 -iname '*.sfz' | sort | while IFS= read -r f; do
  ./sfzcheck GeneralUser-GS.sf2 "$f" 2>err.txt | tr -d '\n'; printf '\t%s\n' "$(grep -ciE 'could not resolve|not found|Removing the region|cannot open|error' err.txt)"
done > check.tsv
# 3. The catalogue
python3 make_catalog.py clones check.tsv
```

Last made: 2026-12-09, 52 instruments, 86 programs (38 under 50 MiB: 354 MiB; 14 larger: 5.7 GiB, VSCO 2 CE alone 3 GiB).

## Levels

`level_db` is measured, not applied: how loud each program sounds against the General MIDI piano. Whether
Ritournelle evens them out (a gain per program) is still to decide.
