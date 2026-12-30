# Regression Example

This directory contains a small regression framework built around:

- polynomial basis functions
- a polynomial regression evaluator
- an MSE cost function
- a QR-based linear regression solver
- an optional adapter for `CppNumericalSolvers` v2

The full explanation is in `Explanations.tex`.

## Build the notes

Run:

```sh
make Explanations.pdf
```

## Build the example

If `CppNumericalSolvers` v2 is installed in the PACS include tree, run:

```sh
make
```

This builds both the direct QR-based solver and the optimization-based path in
`main.cpp`.

If the optional solver is not installed, build without that part:

```sh
make CPPFLAGS_EXTRA=-DNOCPPSOLVER
```

## Optional dependency

The file `CostFunctionProxyCppNumSolver.hpp` requires the
`CppNumericalSolvers` v2 headers. From this directory, install them with:

```sh
cd ../LinearAlgebra/CppNumericalSolvers
make install
cd ../../Regression
```

Reinstall the headers after updating the submodule, then rebuild this directory
with `make clean && make`.

The adapter derives from `cppoptlib::function::FunctionCRTP` with first-order
derivatives. Its const `operator()(parameters, gradient)` returns the cost and
computes the gradient only when the pointer is non-null. The example uses
`cppoptlib::solver::Bfgs` and calls `Minimize` with a `FunctionState` containing
the initial guess. The returned solution's `x` holds the fitted parameters;
the initial guess is not modified. Iteration reporting is attached to the
solver with `SetCallback` in debug builds.

For the degree-five monomial fit, the example disables the default plateau
test (`past = 0`) and sets the gradient tolerance to `1e-10` so that small
changes in the cost do not terminate the optimization prematurely.

## Check the adapter

With the v2 headers installed, run `make check`. This checks the gradient
against finite differences and compares BFGS with QR on deterministic data
for both an overdetermined quadratic fit and the degree-five interpolation
used by the example.
