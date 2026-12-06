#ifndef RLEVAL_WORLDS_PENDULUM_H_
#define RLEVAL_WORLDS_PENDULUM_H_

#include <rleval/World.h>

namespace rleval {

/**
 * Pendulum swing-up as in Gymnasium's Pendulum-v1: a pendulum of 1 m and
 * 1 kg starts at a random angle and has to be swung up and held upright with
 * a torque that is too weak to lift it directly.
 *
 * State: (cos theta, sin theta, thetaDot / 8) with theta = 0 upright. The
 * action is the torque 2 * clip(a, -1, 1). Reward per step:
 * -(theta^2 + 0.1 thetaDot^2 + 0.001 torque^2); 200 steps of 0.05 s.
 */
class Pendulum final : public World {
public:
  static constexpr double maxSpeed = 8.0;
  static constexpr double maxTorque = 2.0;

  std::string name() const override { return "Pendulum"; }
  Eigen::Index stateDimension() const override { return 3; }
  std::size_t maxSteps() const override { return 200; }
  Vector reset(Rng& rng) const override;
  Step step(const Vector& state, double action, Rng& rng) const override;
};

} // namespace rleval

#endif // RLEVAL_WORLDS_PENDULUM_H_
