// Quickstart: train a policy with PoWER on a world of your own, then on a
// built-in one. Build with the project and run build/Quickstart.

#include <algorithm>
#include <cstdio>

#include <rleval/Rollout.h>
#include <rleval/algorithms/Power.h>
#include <rleval/worlds/Acrobot.h>

using namespace rleval;

namespace {

// A world is stateless: reset() returns a start state and step() maps
// (state, action) to the next state and a reward. Here a cart on a rail has
// to stop at the origin: state (position, velocity), action = force.
class Parking final : public World {
public:
  std::string name() const override { return "Parking"; }
  Eigen::Index stateDimension() const override { return 2; }
  std::size_t maxSteps() const override { return 100; }

  Vector reset(Rng& rng) const override {
    Vector state(2);
    state << uniform(rng, -1.0, 1.0), 0.0;
    return state;
  }

  Step step(const Vector& state, double action, Rng&) const override {
    const double force = std::clamp(action, -1.0, 1.0), dt = 0.1;
    Step next;
    next.state = state;
    next.state(1) += dt * force;
    next.state(0) += dt * next.state(1);
    next.reward = -dt * next.state.squaredNorm();
    return next;
  }
};

void train(const World& world, std::size_t updates) {
  Rng rng(42);
  // The policy is a = theta^T s; every algorithm starts from theta = 0.
  Power power(world.stateDimension());
  std::printf("%s\n", world.name().c_str());
  for (std::size_t i = 0; i <= updates; ++i) {
    if (i % (updates / 5) == 0) {
      // Evaluate the noise-free policy on fresh episodes.
      Rng evalRng(7);
      std::printf("  update %3zu: mean return %8.2f\n", i,
                  evaluate(world, power.parameters(), 20, evalRng));
    }
    if (i < updates)
      power.update(world, rng);
  }
}

} // namespace

int main() {
  train(Parking(), 20);
  train(Acrobot(), 50);
}
