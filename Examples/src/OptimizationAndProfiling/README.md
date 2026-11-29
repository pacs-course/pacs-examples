# Optimization, Debugging, and Profiling Examples

These examples show how to investigate C++ programs: measure execution time,
locate a crash, detect a memory leak, inspect heap allocations, and measure
which code was executed. They also illustrate argument aliasing, name
mangling, and assertions used to check preconditions and class invariants.

Some programs contain **intentional errors**. In particular,
`esempio_errore.cpp` accesses an empty vector and `leak.cpp` loses a dynamically
allocated array. Keep these errors while working through the corresponding
exercises.

## Setup and build conventions

Run the commands below from `Examples/src/OptimizationAndProfiling`.
The Makefile includes [`../../Makefile.inc`](../../Makefile.inc), plus a local
`Makefile.inc` if present. Configure the shared file for your compiler and set
`PACS_ROOT` to the absolute path of this checkout's `Examples` directory; see
[the build instructions](../../README.md#how-to-compile-the-examples).
For example, from this directory:

```bash
export PACS_ROOT="$(cd ../.. && pwd)"
```

Install the [Utilities](../Utilities/README.md) before building the numerical
examples. They provide `GetPot`, `chrono.hpp`, `extendedAssert.hpp`, and the
`libpacs` library used by several link commands. The assertion example only
needs the utility headers; `aliasing`, `leak`, and `massif` use standard C++
headers only.

The intended environment is GNU Make and GCC on Linux. Most targets use
`$(CXX)` and the shared compiler flags; `profile` and `callgrind` explicitly
invoke `g++ -std=c++20`. The shared configuration currently selects C++23 for
other targets. The most aggressive `optimize` build uses x86-specific SSE
flags, so that recipe needs adjustment on other architectures.

Running `make` only displays help. Choose a target explicitly. Use
`make -n TARGET` to inspect its commands without executing them.

| Target | Action | Additional tools |
| --- | --- | --- |
| `esempioExtAss` | Build debug and release assertion examples | None |
| `optimize` | Build and run three optimization variants | None |
| `debug` | Build the working and faulty numerical programs | GDB to investigate the fault |
| `leak` | Build and run a leaking program under Memcheck | Valgrind |
| `profile` | Compare profiles at `-O0` and `-O2` | `gprof` |
| `callgrind` | Compare call profiles at `-O0` and `-O3` | Valgrind; optionally KCachegrind |
| `massif` | Record heap usage and generate a text report | Valgrind and `ms_print` |
| `aliasing` | Build the argument-aliasing example | None |
| `coverage` | Run the numerical program and summarize coverage | GCC and `gcov` |
| `lcoverage` | Run it and generate an HTML coverage report | GCC, `lcov`, and `genhtml` |

The profiling, memory-analysis, and coverage targets run their programs;
`debug`, `esempioExtAss`, and `aliasing` only build them.

## The numerical workload: `esempio.cpp`

[`esempio.cpp`](./esempio.cpp) computes the steady temperature distribution in
a cooling fin. In the normalized coordinate `x` on `[0, 1]`, it solves

```text
-theta'' + act * theta = 0
 theta(0) = (To - Te) / Te
 theta'(1) = 0
```

Here `theta` is the temperature excess relative to the ambient temperature
`Te`; physical temperature is `Te * (1 + theta)`. Constants, including the
fin length `L`, are defined in the source. A uniform grid with `M` intervals
has `M + 1` nodal values. The program solves the discrete system by
Gauss-Seidel iteration, stopping when the Euclidean norm of the update is at
most `1e-8`, or after `1,000,000` iterations. This stopping test measures the
change between iterates, rather than the error against the analytic solution.

The input is a file containing a positive integer `M`:

- [`dati`](./dati): `600`, the default workload.
- [`dati_small`](./dati_small): `100`, used by `profile` and `callgrind` to
  reduce the instrumentation cost.

Select an input file with `-i` or `--file`, for example after `make debug`:

```bash
./esempio0_debug -i dati_small
```

The program prints its convergence status and elapsed wall time in
microseconds. It overwrites `result.dat` with three columns:

```text
physical position (x * L)    numerical temperature    analytic temperature
```

The timer includes input, initialization, iteration, analytic evaluation,
and output to disk. It is a measurement of the whole workload, not just the
solver. Input and output errors are not checked in this teaching example:
run from this directory and supply an existing input file containing a
positive integer.

## Comparing compiler optimizations

```bash
make optimize
```

This builds and runs the following variants, all using the default `dati`:

| Executable | Optimization flags |
| --- | --- |
| `esempio0` | `-O0` |
| `esempio2` | `-O2` |
| `esempio3` | `-O3 -ffast-math -funroll-loops -march=native` |

In addition to `-O3`, `esempio3` uses three options that can enable more
aggressive optimizations:

- `-ffast-math` allows transformations that do not preserve all strict
  floating-point semantics, such as reassociating operations. This can make
  arithmetic easier to optimize or vectorize, but may change numerical
  results, especially for special values or expressions sensitive to rounding.
- `-funroll-loops` duplicates loop bodies to reduce loop-control overhead and
  expose more independent work. It can also increase code size and register
  pressure, so it may slow a program down.
- `-march=native` lets the compiler use instruction-set features available on
  the machine doing the build, potentially including faster vector
  instructions. The resulting executable may not run on older or different
  processors.

These options are not guaranteed to help: `-O3` may already perform the useful
transformations, and a workload limited by memory, I/O, or other overhead may
not benefit from faster arithmetic. Larger code or changed floating-point
behavior can also offset a speedup. Since `esempio3` changes several options
at once, compare both timings and numerical results; the comparison does not
isolate the effect of any one option.


Compare elapsed times and convergence messages. Each run replaces
`result.dat`; copy it between runs if you want to compare numerical results.
Repeat measurements under similar system load. File I/O and other work
included in the timer can obscure improvements to the solver. You may imptovr 
the timings by inserting  timers using the C++ chrono facilities.

The third variant changes several options at once, so any speedup cannot be
attributed to `-O3` alone. In particular, `-ffast-math` permits transformations
that relax floating-point rules; inspect numerical results as well as timing.

## Debugging an invalid vector access

```bash
make debug
gdb ./esempio1_debug
```

Inside GDB, use:

```text
run
bt
frame 0
list
print theta.size()
```

[`esempio_errore.cpp`](./esempio_errore.cpp) reads `dati`, constructs an empty
`std::vector<double> theta`, and immediately writes to `theta[0]`. The access
is undefined behavior and typically crashes. Unlike `at()`, `operator[]`
does not check bounds. Inspect the failing access and compare it with the
`M + 1` allocation in `esempio.cpp`. `reserve()` alone would not fix this:
the vector needs elements, created by construction or `resize()`.

The companion `esempio0_debug` is built from the working numerical example.
The faulty version always reads `dati` and does not accept `-i`.

To investigate a saved core dump, enable core files in the current shell
with `ulimit -c unlimited`, then use `gdb ./esempio1_debug /path/to/core`.
Whether a core file is written locally depends on the system's crash-handler
configuration; interactive GDB does not require a core dump.

On an ubuntu distributions you may have to disable apport to get a post-mortem core:

```bash
sudo systemctl stop apport
```
If you want to restore apport do

```bash
sudo systemctl start apport
```

## Checking contracts with extended assertions

```bash
make esempioExtAss DEBUG=yes
./esempioExtAss_debug
./esempioExtAss_release
```

[`esempioExtAss.cpp`](./esempioExtAss.cpp) reads pairs of integer numerators
and denominators from [`Rational.dat`](./Rational.dat), constructs `Rational`
objects, and prints them. [`rational.cpp`](./rational.cpp) checks the
constructor's nonzero-denominator precondition with `PRE_ASSERT` and the
same class invariant during normalization with `INV_ASSERT`.

The supplied data contains `1 0` and `0 0`. With assertions enabled, the debug
program exits at the first invalid pair and reports the message, source
file, and line. To exercise successful construction, temporarily replace the
data with valid pairs such as `1 2` and `6 4`, then restore the original file
afterward.

The release executable adds `-O2 -DNDEBUG`, disabling these checks. With the
supplied invalid data it can consequently construct and print rationals with
zero denominators. Disabling assertions does not make invalid data valid;
assertions are not a substitute for input validation.

`DEBUG=yes` prevents the shared configuration from adding `-DNDEBUG` because
of an inherited `RELEASE` setting. Also check any custom `CPPFLAGS`: a
"debug" executable name and `-g` alone do not guarantee enabled assertions.

## Finding a memory leak

```bash
make leak
```

[`leak.cpp`](./leak.cpp) allocates ten integers with `new[]` in `fibonacci()`.
`createFibonacci()` copies them into a vector but never calls `delete[]` on
the original array. The vector releases its own storage, but cannot release
this separate allocation. The program prints `10th fibonacci number= 89`;
correct output does not imply correct resource management.

The target runs Valgrind Memcheck and writes its diagnostics to `leak.log`.
Find the lost allocation and its call stack. As an exercise, compare releasing
the array after copying with returning a `std::vector<int>` by value, which
expresses ownership without a separate manual cleanup step.

## Inspecting execution profiles

### Sampling and call counts with `gprof`

```bash
make profile
```

The target compiles with `-g -pg`, runs on `dati_small`, and processes
`gmon.out` with `gprof --demangle`. It repeats this at `-O0` and `-O2`, writing
`Profiling_nopt.txt` and `Profiling_opt.txt`. Both builds use the executable
name `esempio0`; the optimized build and its `gmon.out` remain afterward.

Inspect the flat profile and call graph to see where work is spent.
Optimization can inline functions or remove calls, changing the shape of the
profile. Short runs can produce few timing samples, so interpret percentages
with care.

The optional [`gmonPicture.sh`](./gmonPicture.sh) converts a profile into
`profile.dot` and `profiling.png`. It requires `gprof2dot` and Graphviz's
`dot`. After a matching instrumented executable and `gmon.out` are available,
invoke it with `bash gmonPicture.sh ./esempio0`.

### Instrumented call profiles with Callgrind

```bash
make callgrind
kcachegrind callgrind_O0.out
kcachegrind callgrind_03.out
```

The target runs `esempio.cpp` on `dati_small` at `-O0` and `-O3`, producing
`callgrind_O0.out` and `callgrind_03.out`. The second filename contains the
digit **zero** before `3`, as written in the recipe; the Makefile's final
printed viewer commands do not match these filenames.

Use the reports to inspect instruction counts and call relationships.
KCachegrind is an optional viewer, not a prerequisite for collecting data.
Execution under Valgrind is slower than a normal run; use these reports to
locate work rather than treating the instrumented runtime as a benchmark.

## Inspecting heap usage with Massif

```bash
make massif
```

[`provamassif.cpp`](./provamassif.cpp) reserves space for 10,000 doubles,
fills the vector, then adds another element to illustrate capacity growth.
It clears the vector and calls `shrink_to_fit()`, creates 50,000 integers,
and allocates and deletes another array of 10,000 doubles.

Inspect `massif.txt`, generated by `ms_print` from `massif.out`.
`provamassif.log` contains Valgrind diagnostics. Relate the allocation peaks
to the source: `clear()` removes elements without reducing capacity,
`shrink_to_fit()` is a non-binding request, and the vector's growth factor is
implementation-dependent. Massif measures allocation behavior; use Memcheck
for the leak exercise.

## Understanding argument aliasing

```bash
make aliasing
./aliasing
```

[`aliasing.cpp`](./aliasing.cpp) passes the same vector as both an input and
the output of a nested accumulation loop. Although the source comments call
this a convolution, the implemented operation is
`R[i] += A[i] * sum(B[k], k = 1, ..., B.size() - 1)` when inputs do not alias
the output. It is not a general convolution implementation.

- `covol()` repeatedly reads `A[i]` after updating `R[i]`. If `A` and `R`
  refer to the same vector, later reads see the modified value.
- `covol2()` saves `A[i]` before updating `R[i]`, handling aliasing between
  the first and third arguments. It still fails if `B` aliases `R`.
- `covol3()` takes all three vectors by value and returns the result, so the
  loop works on independent copies at the cost of additional storage.

The supplied example prints approximately `6.33825e+30`, then `1000`, then
`1000`. It demonstrates first/third-argument aliasing; try second/third-
argument aliasing separately. This is legal aliasing of objects of the same
type, not a violation of the compiler's strict-aliasing rules. The functions
also assume nonempty `B` and sufficient size for `R`.

## Measuring code coverage

```bash
make coverage
```

The target builds `esempio` with `-fprofile-arcs -ftest-coverage`, runs it on
`dati`, and invokes `gcov -r -j --demangled-names`. It writes the text summary
to `summary.txt`; `-j` requests compressed JSON coverage output
(`*.gcov.json.gz`). The `.gcno` files describe the instrumented code and
`.gcda` files contain execution counts.

For an HTML report:

```bash
make lcoverage
```

This captures execution counts in `coverage.info` and generates
`html/index.html`. Existing `.gcda` data can accumulate counts across runs;
remove old coverage data when you need an independent measurement. Coverage
shows what a particular input exercised, not whether results are correct.
For example, the normal input need not exercise the iteration-limit path.

## Inspecting name mangling

[`namemangling.cpp`](./namemangling.cpp) defines two overloads of `pippo`
and declares, but does not define, `aFunction`. There is no `main()` and no
explicit Makefile target. Compile an object file rather than an executable:

```bash
g++ -c namemangling.cpp
nm namemangling.o
nm --demangle namemangling.o
```

Compare the encoded symbol names with the demangled overload signatures.
The unresolved reference to `aFunction(double const&)` is expected in this
object file.

## Generated files and cleanup

Several targets reuse `esempio0`, `gmon.out`, or `result.dat`, so save reports
and numerical results before running another experiment that overwrites them.

`make clean` removes executables and many generated reports, including all
`*.txt` files and the `html/` directory. `make distclean` additionally removes
`core`, `*.log`, and `gmon.out`. These rules do not remove every generated
artifact: Callgrind reports, `profile.dot`, `profiling.png`, and compressed
`gcov` JSON reports may need to be removed separately.
