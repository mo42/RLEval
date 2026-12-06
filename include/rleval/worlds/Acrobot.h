#ifndef RLEVAL_WORLDS_ACROBOT_H_
#define RLEVAL_WORLDS_ACROBOT_H_

#include <rleval/World.h>

namespace rleval {

/**
 * Acrobot (Sutton 1996; Gymnasium's Acrobot-v1): a two-link pendulum with a
 * motor only at the elbow has to swing its tip above the bar, one link
 * length above the shoulder.
 *
 * Dynamics, constants and RK4 integration (0.2 s per step) as in Gymnasium,
 * except that the torque is continuous, clip(a, -1, 1), instead of
 * {-1, 0, 1}. State: (cos theta1, sin theta1, cos theta2, sin theta2,
 * theta1Dot / 4 pi, theta2Dot / 9 pi), i.e. velocities scaled to [-1, 1].
 * Reward -1 per step until the tip is above the bar; at most 500 steps.
 */
class Acrobot final : public World {
public:
  std::string name() const override { return "Acrobot"; }
  Eigen::Index stateDimension() const override { return 6; }
  std::size_t maxSteps() const override { return 500; }
  Vector reset(Rng& rng) const override;
  Step step(const Vector& state, double action, Rng& rng) const override;

  /** Height of the tip above the shoulder, in link lengths. */
  static double tipHeight(const Vector& state);
};

} // namespace rleval

#endif // RLEVAL_WORLDS_ACROBOT_H_
