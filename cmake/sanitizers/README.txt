Building with a sanitiser
=========================

  cmake -S . -B buildasan -DBUILD_TESTING=ON -DSANITIZER=address+undefined
  make -C buildasan -j8
  cd buildasan && ctest

SANITIZER takes one of: none (the default), address, undefined,
address+undefined, thread, leak. AddressSanitizer and ThreadSanitizer
cannot be combined, so the option takes one value and not a list.

The degradation library alone configures and builds in about a minute,
which is the cheapest useful job:

  cmake -S . -B buildasan -DBUILD_ONLY_DEGRADATIONS=ON -DBUILD_TESTING=ON \
        -DSANITIZER=address+undefined

The files next to this one are suppression lists. They are not applied
automatically: a sanitiser reads them from its own environment variable,
which has to name an absolute path.

AddressSanitizer and UndefinedBehaviorSanitizer
-----------------------------------------------

  export ASAN_OPTIONS=detect_leaks=1:detect_stack_use_after_return=1:abort_on_error=0
  export LSAN_OPTIONS=suppressions=$PWD/cmake/sanitizers/lsan.supp
  export UBSAN_OPTIONS=suppressions=$PWD/cmake/sanitizers/ubsan.supp:print_stacktrace=1:halt_on_error=1

UBSan prints and goes on by default, which hides the first error in the
noise of the ones after it: halt_on_error=1 stops at the first. It also
stops at the reports of lzham, the codec of the .brs meshes, which reads
unaligned integers on purpose: ubsan.supp drops those, and the suite is
then quiet.

With Apple clang, -fsanitize=vptr is added to "undefined": its
-fsanitize=undefined leaves out the check of the dynamic type of a
downcast, which gcc and the clang of Linux include.

ThreadSanitizer
---------------

  export TSAN_OPTIONS=suppressions=$PWD/cmake/sanitizers/tsan.supp:second_deadlock_stack=1

ThreadSanitizer only sees the synchronisation of the code it
instrumented. The OpenCV libraries and the thread pool below them are not
rebuilt here, so cv::parallel_for_ hands the work over through
synchronisation TSan cannot see: the calling thread fills a
cv::ParallelLoopBody, the pool passes it to a worker, and the worker
reading its own fields is reported as racing with the thread that filled
them. The loops of the degradations call dc::parallelFor()
(framework/src/Degradations/ParallelFor.hpp) instead, which tells TSan of
those hand-offs: nothing is suppressed, and a race between two pieces of
a loop, or with another thread, is still reported. A new loop must go
through it too, or it will be reported.

Without TSAN_OPTIONS the suppressions are not read and ctest fails on
reports from inside OpenCV and the libraries below it (frees, copies and
lock orders of code this tree does not compile). With it, the suite is
quiet.

The suppressions name functions, so they only match frames that
ThreadSanitizer can name. It needs llvm-symbolizer for that, which it
looks for as "llvm-symbolizer" on the PATH: Ubuntu installs it as
llvm-symbolizer-18, and without it every frame is "<null>", nothing is
suppressed, and eight tests fail. Name it in TSAN_OPTIONS:

  export TSAN_OPTIONS=external_symbolizer_path=/usr/lib/llvm-18/bin/llvm-symbolizer:$TSAN_OPTIONS

mutex:__nptl_deallocate_tsd also needs the debug symbols of glibc
(libc6-dbg on Debian and Ubuntu): it is an internal function of libc,
which a stripped libc does not name.

The test written for this job is tests/Degradations/testConcurrency.cpp,
which calls every exported degradation from eight threads at once.

A called_from_lib pattern has to match exactly one loaded library:
ThreadSanitizer stops at startup, before the first test, when one matches
two. That is why tsan.supp names libtbb.so and libtbbmalloc.so and not
libtbb.

ThreadSanitizer and the python module
-------------------------------------

The python module can be run under ThreadSanitizer too: its functions
release the GIL, so python threads run the degradations at the same time
(tests/python, TestThreads). The module is instrumented with the rest of
the build; python, numpy and OpenCV are not, so a race that only involves
them is not seen.

  cmake -S . -B buildtsan -DBUILD_ONLY_DEGRADATIONS=ON -DBUILD_TESTING=ON \
        -DBUILD_PYTHON_WRAPPER=ON -DSANITIZER=thread \
        -DPython_EXECUTABLE=<python with numpy and pytest>
  cmake --build buildtsan

The interpreter is not built with the sanitiser, so its runtime has to be
loaded before it, or importing the module fails.

On macOS, with clang:

  RT=$(clang -print-file-name=libclang_rt.tsan_osx_dynamic.dylib)

macOS refuses to load a sanitiser runtime into a program signed with the
hardened runtime ("Sanitizer load violates platform policy"), as the
python of python.org is. Run a copy of the interpreter signed without it.
The copy is Python.app/Contents/MacOS/Python of the framework, not
bin/python3, which is only a launcher that runs the former:

  F=/Library/Frameworks/Python.framework/Versions/3.13
  cp $F/Resources/Python.app/Contents/MacOS/Python /tmp/tsanpython
  codesign -f -s - /tmp/tsanpython

The copy still loads the installed framework. The packages of a venv are
given through PYTHONPATH:

  DYLD_INSERT_LIBRARIES=$RT \
  TSAN_OPTIONS=suppressions=$PWD/cmake/sanitizers/tsan.supp \
  PYTHONPATH=$PWD/buildtsan/wrapper/python:<venv>/lib/python3.13/site-packages \
  /tmp/tsanpython -m pytest tests/python

DYLD_INSERT_LIBRARIES applies to every program started with it: run the
interpreter directly, not through another program (a timeout wrapper,
perl), which the runtime is then loaded into, and which aborts.

On macOS, OpenCV hands its work over through libdispatch, which
ThreadSanitizer intercepts there: the thread pool reports that tsan.supp
drops on linux do not appear, with or without it.

To check that the setup sees races at all, before trusting a quiet run,
call an instrumented function that races, from two python threads:

  printf 'long n;\nvoid f(void) { for (int i = 0; i < 100000; ++i) n++; }\n' > racy.c
  clang -g -fsanitize=thread -shared racy.c -o libracy.dylib
  DYLD_INSERT_LIBRARIES=$RT /tmp/tsanpython -c "import ctypes, threading; \
    f = ctypes.CDLL('./libracy.dylib').f; \
    t = [threading.Thread(target=f) for _ in range(2)]; \
    [x.start() for x in t]; [x.join() for x in t]"

It must print "WARNING: ThreadSanitizer: data race".

On linux (not tried): LD_PRELOAD instead of DYLD_INSERT_LIBRARIES, with
$(gcc -print-file-name=libtsan.so) for gcc; no code signature to remove.

Leaks
-----

LeakSanitizer comes with AddressSanitizer on linux
(ASAN_OPTIONS=detect_leaks=1, which is the default there), so
-DSANITIZER=leak is only useful to look for leaks without the rest of the
AddressSanitizer cost.

Qt allocates once and keeps what it allocates for the lifetime of the
process, so the GUI targets report leaks that are not ones; lsan.supp
drops the known ones.
