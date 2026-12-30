/*
 * main.cpp
 *
 *  Created on: Jan 24, 2019
 *      Author: forma
 */
#include "RegressionSolver.hpp"
#include <MSECostFunction.hpp>
#include <PolynomialRegressionEvaluator.hpp>
// If I have CppNumericalSolvers installed
#ifndef NOCPPSOLVER
#include "CostFunctionProxyCppNumSolver.hpp"
#include "cppoptlib/solver/bfgs.h"
#endif

#include <iostream>
#include <limits>
#include <random>

int
main()
{
  using namespace LinearAlgebra;
  // The libary for linear algebra to use. At the moment only EIGEN is
  // implemented You need to use constexpr since we need to pass it as tempalte
  // argument and a template valued argument must be a constant expression NOTE
  // however thaat, for compatibility with previous versions of C++ it is
  // possible to just declare libraryToUse const. And it can be passed as
  // tempalte argument all the same.

  constexpr LinearAlgebra::LinearAlgebraLibrary libraryToUse =
    LinearAlgebra::EIGEN;
  // I use polynomials of degree 5.
  std::size_t                                   n = 5;
  PolynomialMonomialBasisFunction<libraryToUse> modelBasis{n};
  using Model = PolynomialRegressionEvaluator<
    PolynomialMonomialBasisFunction<libraryToUse> >;
  Model model(modelBasis);
  using Vector = LinearAlgebra::RegressionTraits<libraryToUse>::Vector;
  Vector trainx(6);
  Vector trainy(6);
  Vector testx(2);
  Vector testy(2);
  // train data follow a quadratic with a small perturbation, just for test
  // Probably the result will be an overfitting....
  // you may try something different!
  // I use the random device to give entropy!
  std::random_device r;
  // the random engine is initialised with the random device.
  // Each run will be different since I will be using a different realization.
  std::mt19937 rand(r());
  // I assume error nomally distributed with mean zero and small variance
  std::normal_distribution<double> normaldist(0.0, 1e-2);
  for(Eigen::Index i = 0; i < trainx.size(); ++i)
    {
      trainx(i) = static_cast<double>(i);
      trainy(i) = static_cast<double>(i * i) + normaldist(rand);
    }

  LinearRegressionSolverMSE<Model> L(model);
  auto                             param = L.solve(trainx, trainy);
  std::cout << " With the QR factorization\n Parameters:\n";
  std::cout << param << std::endl;
  MSECostFunction<Model> J(model);
  std::cout << "Training MSE error:\n";
  std::cout << J.eval(trainx, trainy, param) << std::endl;
  testx << 4.5, 8.0; // these are just made up to tast the code!
  testy << 4.5 * 4.5 + normaldist(rand), 8.0 * 8.0 + normaldist(rand);
  std::cout << "Generalization error:\n";
  std::cout << J.eval(testx, testy, param) << std::endl;
  std::cout << "Values at the test points:\n";
  std::cout << model.eval(testx[0], param) << " " << model.eval(testx[1], param)
            << std::endl;

#ifndef NOCPPSOLVER
  using Problem = CostFunctionProxyCppSolver<MSECostFunction<Model> >;
  Problem f(J, trainx, trainy);
  using Solver = cppoptlib::solver::Bfgs<Problem>;
  Solver solver;
  // The monomial fit is poorly scaled: require a small gradient instead of
  // stopping when the cost appears to plateau over a few iterations.
  solver.stopping_progress.past = 0;
  solver.stopping_progress.gradient_norm = 1e-10;
#ifndef NDEBUG
  solver.SetCallback(
    cppoptlib::solver::PrintProgressCallback<Problem, Solver::StateType>(
      std::cout));
#endif
  // Initial guess, set to zero. Minimize returns the optimized parameters.
  Vector const guess = Vector::Zero(model.size());
  auto const [solution, progress] =
    solver.Minimize(f, cppoptlib::function::FunctionState(guess));
  auto const &optParam = solution.x;
  std::cout << "\nResults from optimization\nIterations: "
            << progress.num_iterations << "\nTermination: " << progress.status
            << "\nParameters:\n " << optParam << std::endl;
  std::cout << "Training MSE error:\n";
  std::cout << "J= " << J.eval(trainx, trainy, optParam) << std::endl;
  std::cout << "Generalization error:\n";
  std::cout << J.eval(testx, testy, optParam) << std::endl;
  std::cout << "Values at the test points:\n";
  std::cout << model.eval(testx[0], optParam) << " "
            << model.eval(testx[1], optParam) << std::endl;

#endif
}
