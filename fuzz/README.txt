Fuzz targets
============

Three readers take bytes they do not control and build an object from
them: the font readers (FontFileManager::readFont, which dispatches to the
binary .bof reader and the XML .of one), the document XML loader
(XMLDocumentLoader), and the BRS mesh reader (readBRS, and
decodeBRSData for what its decompression gives). Every size, count and geometry of the result comes
from the file, and the sizes end up in allocations, which is where the
bugs those two readers have had came from. They are pure
bytes -> object functions, which is the shape libFuzzer wants.

Building
--------

libFuzzer is a clang feature; there is no gcc equivalent.

  cmake -S . -B buildfuzz -DCMAKE_CXX_COMPILER=clang++ \
        -DCMAKE_C_COMPILER=clang -DBUILD_FUZZERS=ON \
        -DSANITIZER=address+undefined
  make -C buildfuzz fuzz_font fuzz_xmldocument fuzz_brs fuzz_seeds -j8

A fuzz target without a sanitiser only finds the crashes that happen to be
fatal, which misses most of the point: pass SANITIZER as above.

Running
-------

  cd buildfuzz/fuzz
  ./fuzz_font corpus_font seeds_font -max_total_time=600 -max_len=65536
  ./fuzz_xmldocument corpus_xmldocument seeds_xmldocument -max_total_time=600 -max_len=65536
  ./fuzz_brs corpus_brs seeds_brs -max_total_time=600 -max_len=65536

The seeds_* directories hold inputs the readers accept, so that a run
starts from them rather than from nothing: small fonts (.bof and .of) and
meshes (.brs, and the decompressed data that fuzz_brs also decodes),
written at build time by make_seeds with the writers of the project, and
the document of fuzz/seeds_xmldocument. Each one is at most 64 KB:
libFuzzer cuts an input longer than -max_len, and a reader refuses what is
left of a cut file. libFuzzer writes the inputs it keeps into the first
directory, corpus_*, so a later run starts where the last one stopped;
the seeds are not changed.

Without -max_len, libFuzzer takes the size of the largest input of the
corpus: give it, so that an input kept from a long run does not slow the
next ones. The larger files of data/ can be added as one more directory,
for a long run with a larger -max_len.

The tests fuzzSeeds_font, fuzzSeeds_brs and fuzzSeeds_xmldocument (ctest)
run each target once on each of its seeds, without fuzzing.

Useful options:

  -max_len=65536        a font or a document is never a megabyte
  -timeout=25           an input that takes longer is a finding of its own
  -rss_limit_mb=2048    so is one that asks for more memory than that
  -jobs=8 -workers=8    eight processes in parallel
  -runs=100000          a bounded run, for a CI job
  -only_ascii=1         for the XML target

A crash is written as crash-<sha1> in the working directory; the input is
replayed with

  ./fuzz_font crash-<sha1>

Minimising a crashing input:

  ./fuzz_font -minimize_crash=1 -runs=10000 crash-<sha1>

In CI
-----

A bounded run makes a usable job; it is not a substitute for a long one,
but it catches a regression on the corpus that has accumulated:

  ./fuzz_font corpus_font seeds_font -runs=50000 -max_len=65536 -timeout=25
