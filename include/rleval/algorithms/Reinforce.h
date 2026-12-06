#ifndef RLEVAL_ALGORITHMS_REINFORCE_H_
#define RLEVAL_ALGORITHMS_REINFORCE_H_

#include <cstddef>

#include <Eigen/Dense>

#include <rleval/Algorithm.h>
#include <rleval/Rollout.h>

namespace rleval {

struct ReinforceOptions {
  /** Rollouts per update. */
  std::size_t rollouts = 20;
  /** Standard deviation of the Gaussian action noise. */
  double actionNoise = 0.5;
  /** Length of every parameter step (normalised gradient ascent). */
  double stepSize = 0.5;
};

/**
 * Episodic REINFORCE (Williams 1992) with the variance-minimising baseline of
 * Peters & Schaal (2008).
 *
 * The policy is Gaussian, a ~ N(theta^T s, sigma^2), so the score of an
 * episode is sum_t (a_t - theta^T s_t) s_t / sigma^2. The gradient estimate
 * per component d is mean_i score_id (R_i - b_d) with the optimal baseline
 * b_d = sum_i score_id^2 R_i / sum_i score_id^2. Then theta moves stepSize
 * along the normalised gradient.
 */
class Reinforce final : public Algorithm {
public:
  explicit Reinforce(Eigen::Index dimension, ReinforceOptions settings = {})
      : theta(Vector::Zero(dimension)), options(settings) {}

  std::string name() const override { return "REINFORCE"; }
  const Vector& parameters() const override { return theta; }

  std::size_t update(const World& world, Rng& rng) override {
    const auto n = static_cast<Eigen::Index>(options.rollouts);
    const double variance = options.actionNoise * options.actionNoise;
    Eigen::MatrixXd scores = Eigen::MatrixXd::Zero(n, theta.size());
    Vector returns(n);
    for (Eigen::Index i = 0; i < n; ++i) {
      auto policy = [this](const Vector& state, Rng& r) {
        return theta.dot(state) + options.actionNoise * normal(r);
      };
      auto score = [&](const Vector& state, double action, double) {
        scores.row(i) +=
            ((action - theta.dot(state)) / variance) * state.transpose();
      };
      returns(i) = rollout(world, policy, rng, score);
    }
    Vector gradient(theta.size());
    for (Eigen::Index d = 0; d < theta.size(); ++d) {
      const Vector squared = scores.col(d).array().square();
      const double denominator = squared.sum();
      const double baseline =
          denominator > 0.0 ? squared.dot(returns) / denominator : 0.0;
      gradient(d) = scores.col(d).dot((returns.array() - baseline).matrix()) /
                    static_cast<double>(n);
    }
    const double norm = gradient.norm();
    if (norm > 0.0)
      theta += (options.stepSize / norm) * gradient;
    return options.rollouts;
  }

private:
  Vector theta;
  ReinforceOptions options;
};

} // namespace rleval

#endif // RLEVAL_ALGORITHMS_REINFORCE_H_
