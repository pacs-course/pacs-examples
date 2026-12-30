#include "CostFunctionProxyCppNumSolver.hpp"
#include "RegressionSolver.hpp"
#include "cppoptlib/solver/bfgs.h"

#include <cmath>
#include <iostream>

namespace
{
int
checkFit(unsigned int degree, Eigen::VectorXd const &x)
{
  using namespace LinearAlgebra;
  using Basis = PolynomialMonomialBasisFunction<EIGEN>;
  using Model = PolynomialRegressionEvaluator<Basis>;
  using Vector = RegressionTraits<EIGEN>::Vector;
  using Problem = CostFunctionProxyCppSolver<MSECostFunction<Model>>;
  using Solver = cppoptlib::solver::Bfgs<Problem>;

  Model const                  model(Basis{degree});
  MSECostFunction<Model> const cost(model);
  Vector                       y(x.size());
  Vector                       parameters = Vector::Zero(model.size());
  parameters.head(3) << 1.5, -2.0, 0.75;
  for(Eigen::Index i = 0; i < x.size(); ++i)
    y[i] = model.eval(x[i], parameters) + 0.01 * (static_cast<int>(i % 3) - 1);

  Problem const objective(cost, x, y);
  Vector const  guess = Vector::Zero(model.size());
  Vector        gradient;
  double const  value = objective(guess, &gradient);
  if(value != objective(guess))
    {
      std::cerr << "Value-only and gradient evaluations disagree\n";
      return 1;
    }

  // Check the adapter's gradient independently using central differences.
  Vector           numericalGradient(guess.size());
  constexpr double step = 1e-6;
  for(Eigen::Index i = 0; i < guess.size(); ++i)
    {
      Vector plus = guess;
      Vector minus = guess;
      plus[i] += step;
      minus[i] -= step;
      numericalGradient[i] =
        (objective(plus) - objective(minus)) / (2.0 * step);
    }
  if(!gradient.isApprox(numericalGradient, 1e-7))
    {
      std::cerr << "Adapter gradient disagrees with finite differences\n";
      return 1;
    }

  // Both solvers must find the same least-squares minimum and parameters.
  auto const qrParameters = LinearRegressionSolverMSE<Model>(model).solve(x, y);
  Solver     solver;
  solver.stopping_progress.gradient_norm = 1e-10;
  solver.stopping_progress.past = 0;
  auto const [solution, progress] =
    solver.Minimize(objective, cppoptlib::function::FunctionState(guess));
  if(!solution.x.isApprox(qrParameters, 1e-6) ||
     !std::isfinite(solution.value) ||
     std::abs(solution.value - cost.eval(x, y, qrParameters)) > 1e-10)
    {
      std::cerr << "BFGS disagrees with the QR least-squares solution: "
                << progress.status << '\n';
      return 1;
    }

  return 0;
}
} // namespace

int
main()
{
  // An overdetermined quadratic fit and the example's degree-five fit.
  if(checkFit(2, Eigen::VectorXd::LinSpaced(11, -1.0, 1.0)) != 0 ||
     checkFit(5, Eigen::VectorXd::LinSpaced(6, 0.0, 5.0)) != 0)
    return 1;

  std::cout << "CppNumericalSolvers v2 adapter and BFGS checks passed\n";
}
