#ifndef RLEVAL_ROLLOUT_H_
#define RLEVAL_ROLLOUT_H_

#include <cstddef>
#include <utility>

#include <rleval/World.h>

namespace rleval {

/**
 * Run one episode and return its undiscounted return.
 *
 * policy: callable (const Vector& state, Rng&) -> double action
 * observe: callable (const Vector& state, double action, double reward),
 *          called once per step
 */
template <typename Policy, typename Observer>
double rollout(const World& world, Policy&& policy, Rng& rng,
               Observer&& observe) {
  Vector state = world.reset(rng);
  double sum = 0.0;
  for (std::size_t t = 0; t < world.maxSteps(); ++t) {
    const double action = policy(state, rng);
    Step step = world.step(state, action, rng);
    observe(state, action, step.reward);
    sum += step.reward;
    if (step.terminated)
      break;
    state = std::move(step.state);
  }
  return sum;
}

template <typename Policy>
double rollout(const World& world, Policy&& policy, Rng& rng) {
  return rollout(world, std::forward<Policy>(policy), rng,
                 [](const Vector&, double, double) {});
}

/** Deterministic linear policy a = theta^T s. */
inline auto linearPolicy(const Vector& theta) {
  return [&theta](const Vector& state, Rng&) { return theta.dot(state); };
}

/** Mean return of the deterministic linear policy over several episodes. */
inline double evaluate(const World& world, const Vector& theta,
                       std::size_t episodes, Rng& rng) {
  double sum = 0.0;
  for (std::size_t i = 0; i < episodes; ++i)
    sum += rollout(world, linearPolicy(theta), rng);
  return sum / static_cast<double>(episodes);
}

} // namespace rleval

#endif // RLEVAL_ROLLOUT_H_
