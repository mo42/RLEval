#ifndef RLEVAL_ALGORITHMS_FINITEDIFFERENCE_H_
#define RLEVAL_ALGORITHMS_FINITEDIFFERENCE_H_

#include <cstddef>

#include <Eigen/Dense>

#include <rleval/Algorithm.h>
#include <rleval/Rollout.h>

namespace rleval {

struct FiniteDifferenceOptions {
  /** Perturbed rollouts per update (plus one unperturbed reference). */
  std::size_t rollouts = 20;
  /** Standard deviation of the parameter perturbations. */
  double perturbation = 0.5;
  /** Length of every parameter step (normalised gradient ascent). */
  double stepSize = 0.5;
};

/**
 * Finite-difference policy gradient (see Peters & Schaal 2008, "Reinforcement
 * learning of motor skills with policy gradients", section 3.1).
 *
 * Each update perturbs theta randomly, measures the change of the return of
 * one deterministic rollout per perturbation and estimates the gradient by
 * linear regression: g = (D^T D)^-1 D^T dJ. Then theta moves stepSize along
 * g / |g|.
 */
class FiniteDifference final : public Algorithm {
public:
  explicit FiniteDifference(Eigen::Index dimension,
                            FiniteDifferenceOptions settings = {})
      : theta(Vector::Zero(dimension)), options(settings) {}

  std::string name() const override { return "Finite differences"; }
  const Vector& parameters() const override { return theta; }

  std::size_t update(const World& world, Rng& rng) override {
    const auto n = static_cast<Eigen::Index>(options.rollouts);
    Eigen::MatrixXd perturbations(n, theta.size());
    Vector returnDifferences(n);
    const double reference = rollout(world, linearPolicy(theta), rng);
    for (Eigen::Index i = 0; i < n; ++i) {
      const Vector delta =
          options.perturbation * normalVector(theta.size(), rng);
      const Vector perturbed = theta + delta;
      perturbations.row(i) = delta.transpose();
      returnDifferences(i) =
          rollout(world, linearPolicy(perturbed), rng) - reference;
    }
    const Vector gradient =
        perturbations.colPivHouseholderQr().solve(returnDifferences);
    const double norm = gradient.norm();
    if (norm > 0.0)
      theta += (options.stepSize / norm) * gradient;
    return options.rollouts + 1;
  }

private:
  Vector theta;
  FiniteDifferenceOptions options;
};

} // namespace rleval

#endif // RLEVAL_ALGORITHMS_FINITEDIFFERENCE_H_
