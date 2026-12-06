#ifndef RLEVAL_WORLDS_POINTMASS_H_
#define RLEVAL_WORLDS_POINTMASS_H_

#include <rleval/World.h>

namespace rleval {

/**
 * Regulating a point mass (double integrator) to the origin, a minimal
 * linear-quadratic control task with an actuator limit.
 *
 * State: (x, v); dynamics v += dt * a, x += dt * v with a clipped to [-1, 1]
 * and dt = 0.05 s over 10 s. Reward -dt * (x^2 + 0.1 a^2) per step. Leaving
 * |x| <= 2 ends the episode with a fixed penalty of 40, the cost of sitting at
 * the edge for a whole episode. Dense reward; a good linear policy is a PD
 * controller.
 */
class PointMass final : public World {
public:
  static constexpr double dt = 0.05;
  static constexpr double maxPosition = 2.0;
  static constexpr double actionCost = 0.1;

  std::string name() const override { return "Point mass"; }
  Eigen::Index stateDimension() const override { return 2; }
  std::size_t maxSteps() const override { return 200; }
  Vector reset(Rng& rng) const override;
  Step step(const Vector& state, double action, Rng& rng) const override;
};

} // namespace rleval

#endif // RLEVAL_WORLDS_POINTMASS_H_
