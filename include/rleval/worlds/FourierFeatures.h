#ifndef RLEVAL_WORLDS_FOURIERFEATURES_H_
#define RLEVAL_WORLDS_FOURIERFEATURES_H_

#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>

#include <Eigen/Dense>

#include <rleval/World.h>

namespace rleval {

/**
 * Adds random Fourier features to the state of another world, so that a
 * policy that is linear in its parameters becomes nonlinear in the state
 * (Rahimi & Recht 2007; used for policies by Rajeswaran et al. 2017,
 * "Towards Generalization and Simplicity in Continuous Control").
 *
 * The state is [s; phi(s)] with phi_i(s) = sqrt(2 / K) sin(p_i^T s / nu + b_i),
 * p_i ~ N(0, I), b_i ~ U(-pi, pi), drawn once from the given seed. The
 * wrapped world only sees s, so all algorithms work unchanged.
 */
class FourierFeatures final : public World {
public:
  FourierFeatures(const World& world, Eigen::Index features, double bandwidth,
                  std::uint64_t seed)
      : base(world), rawDimension(world.stateDimension()),
        projection(features, world.stateDimension()), phase(features) {
    Rng rng(seed);
    for (Eigen::Index i = 0; i < features; ++i) {
      for (Eigen::Index j = 0; j < rawDimension; ++j)
        projection(i, j) = normal(rng) / bandwidth;
      phase(i) = uniform(rng, -std::numbers::pi, std::numbers::pi);
    }
  }

  std::string name() const override { return base.name(); }
  Eigen::Index stateDimension() const override {
    return rawDimension + projection.rows();
  }
  std::size_t maxSteps() const override { return base.maxSteps(); }
  std::optional<double> knownBestReturn() const override {
    return base.knownBestReturn();
  }

  Vector reset(Rng& rng) const override { return lift(base.reset(rng)); }

  Step step(const Vector& state, double action, Rng& rng) const override {
    Step step = base.step(state.head(rawDimension), action, rng);
    step.state = lift(step.state);
    return step;
  }

  /** The wrapped world's state within a lifted state. */
  Vector raw(const Vector& state) const { return state.head(rawDimension); }

private:
  Vector lift(const Vector& raw) const {
    Vector state(stateDimension());
    state.head(rawDimension) = raw;
    state.tail(projection.rows()) =
        (projection * raw + phase).array().sin().matrix() *
        std::sqrt(2.0 / static_cast<double>(projection.rows()));
    return state;
  }

  const World& base;
  Eigen::Index rawDimension;
  Eigen::MatrixXd projection;
  Vector phase;
};

} // namespace rleval

#endif // RLEVAL_WORLDS_FOURIERFEATURES_H_
