// Self-contained tests of the worlds, statistics, algorithms and benchmark.
// Exit code 0 if every check passes.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <rleval/Benchmark.h>
#include <rleval/Rollout.h>
#include <rleval/Statistics.h>
#include <rleval/algorithms/CrossEntropy.h>
#include <rleval/algorithms/FiniteDifference.h>
#include <rleval/algorithms/Power.h>
#include <rleval/algorithms/Reinforce.h>
#include <rleval/worlds/Acrobot.h>
#include <rleval/worlds/CartPole.h>
#include <rleval/worlds/CartPoleSwingUp.h>
#include <rleval/worlds/DoublePole.h>
#include <rleval/worlds/FourierFeatures.h>
#include <rleval/worlds/MountainCar.h>
#include <rleval/worlds/Pendulum.h>
#include <rleval/worlds/PointMass.h>

using namespace rleval;

namespace {

int failures = 0;

void check(bool condition, const std::string& what) {
  if (!condition) {
    ++failures;
    std::cerr << "  FAILED: " << what << '\n';
  }
}

void checkNear(double actual, double expected, double tolerance,
               const std::string& what) {
  check(std::abs(actual - expected) <= tolerance,
        what + " (got " + std::to_string(actual) + ", expected " +
            std::to_string(expected) + ")");
}

Vector vec(std::initializer_list<double> values) {
  return Eigen::Map<const Vector>(values.begin(),
                                  static_cast<Eigen::Index>(values.size()));
}

/** One-step bandit: reward -(a - 2)^2 for the constant feature 1. */
class Bandit final : public World {
public:
  std::string name() const override { return "Bandit"; }
  Eigen::Index stateDimension() const override { return 1; }
  std::size_t maxSteps() const override { return 1; }
  Vector reset(Rng&) const override { return Vector::Ones(1); }
  Step step(const Vector& state, double action, Rng&) const override {
    return {state, -(action - 2.0) * (action - 2.0), true};
  }
};

// --- Worlds -----------------------------------------------------------------

void testRollout() {
  Rng rng(1);
  CartPole cartPole;
  std::size_t steps = 0;
  const double ret = rollout(
      cartPole, [](const Vector&, Rng&) { return 1.0; }, rng,
      [&](const Vector&, double, double) { ++steps; });
  check(steps < 100, "rollout stops when the pole falls");
  checkNear(ret, static_cast<double>(steps), 0.0, "cart pole: +1 per step");

  PointMass pointMass; // never terminates with a stabilising controller
  steps = 0;
  const Vector pd = vec({-2.0, -2.0});
  rollout(pointMass, linearPolicy(pd), rng,
          [&](const Vector&, double, double) { ++steps; });
  check(steps == pointMass.maxSteps(), "rollout truncates at the time limit");
}

void testCartPole() {
  CartPole world;
  check(CartPole::failed(vec({2.5, 0, 0, 0})), "cart pole: off the track");
  check(CartPole::failed(vec({0, 0, 0.25, 0})), "cart pole: pole fell");
  check(!CartPole::failed(vec({0, 0, 0.1, 0})), "cart pole: still up");
  Rng rng(2);
  // Push towards the side the pole leans to, and back towards the centre.
  checkNear(evaluate(world, vec({0.1, 0.5, 10.0, 1.0}), 20, rng), 1000.0, 0.0,
            "cart pole: a simple linear controller balances");
}

void testDoublePole() {
  Vector tilted = Vector::Zero(6);
  tilted(2) = 0.1;
  check(DoublePole::derivative(tilted, 0.0)(3) > 0.0,
        "double pole: a tilted pole falls further");
  const Vector push = DoublePole::derivative(Vector::Zero(6), 10.0);
  check(push(1) > 0.0 && push(3) < 0.0 && push(5) < 0.0,
        "double pole: pushing right tilts the poles left");
  // Linear-quadratic regulator for the linearised dynamics (computed
  // offline): proves that a linear policy can solve the task.
  DoublePole world;
  Rng rng(3);
  checkNear(
      evaluate(world, vec({-0.30, -0.62, -10.96, -2.89, 7.24, 0.68}), 2, rng),
      1000.0, 0.0, "double pole: the LQR controller balances");
  check(evaluate(world, Vector::Zero(6), 1, rng) < 50.0,
        "double pole: doing nothing fails quickly");
}

void testMountainCar() {
  MountainCar world;
  Rng rng(4);
  // Energy pumping: push in the direction of the velocity.
  const double ret = evaluate(world, vec({0.0, 100.0}), 5, rng);
  check(ret > -200.0, "mountain car: energy pumping reaches the goal (" +
                          std::to_string(ret) + ")");
  checkNear(evaluate(world, Vector::Zero(2), 3, rng), -1000.0, 0.0,
            "mountain car: doing nothing never reaches the goal");
  const Vector start = vec({-0.5, 0.0});
  checkNear(world.step(start, 1000.0, rng).state(1),
            world.step(start, 1.0, rng).state(1), 1e-15,
            "mountain car: the force is clipped");
}

void testPointMass() {
  PointMass world;
  Rng rng(5);
  const double pd = evaluate(world, vec({-2.0, -2.0}), 20, rng);
  const double zero = evaluate(world, Vector::Zero(2), 20, rng);
  check(pd > -1.0 && pd > zero, "point mass: a PD controller works");
  const Step out = world.step(vec({1.99, 1.0}), 1.0, rng);
  check(out.terminated && out.reward < -39.0,
        "point mass: leaving the track ends the episode with a penalty");
}

void testPendulum() {
  const Pendulum world;
  Rng rng(6);
  // Without torque, a pendulum released 1 rad from upright swings through the
  // bottom and back up: semi-implicit Euler nearly conserves energy.
  Vector state = vec({std::cos(1.0), std::sin(1.0), 0.0});
  double lowest = 0.0;
  for (int i = 0; i < 200; ++i) {
    state = world.step(state, 0.0, rng).state;
    lowest = std::max(lowest, std::abs(std::atan2(state(1), state(0))));
  }
  check(lowest > 3.0, "pendulum: a free pendulum swings through the bottom");
  const Step upright = world.step(vec({1.0, 0.0, 0.0}), 0.0, rng);
  checkNear(upright.reward, 0.0, 0.0, "pendulum: upright and still costs 0");
  checkNear(world.step(vec({0.0, 1.0, 0.0}), 5.0, rng).state(2),
            world.step(vec({0.0, 1.0, 0.0}), 1.0, rng).state(2), 1e-15,
            "pendulum: the torque is clipped");
}

void testAcrobot() {
  const Acrobot world;
  Rng rng(7);
  Vector state = world.reset(rng);
  checkNear(Acrobot::tipHeight(state), -2.0, 0.05,
            "acrobot: starts hanging down");
  double highest = -2.0;
  for (int i = 0; i < 500; ++i) {
    state = world.step(state, 0.0, rng).state;
    highest = std::max(highest, Acrobot::tipHeight(state));
  }
  check(highest < -1.9, "acrobot: without torque it stays down");
  checkNear(Acrobot::tipHeight(vec({-1.0, 0.0, 1.0, 0.0, 0.0, 0.0})), 2.0,
            1e-12, "acrobot: tip height of the upright pose");
  // A linear policy found by the cross-entropy method swings up reliably.
  Rng linearRng(8);
  const double linear = evaluate(
      world, vec({2.59, -6.94, -3.71, -8.01, -13.39, 33.59}), 20, linearRng);
  check(linear > -150.0, "acrobot: a linear policy reaches the bar");
}

void testCartPoleSwingUp() {
  const CartPoleSwingUp world;
  Rng rng(9);
  const Vector start = world.reset(rng);
  check(start(2) < -0.99, "swing-up: the pole starts hanging down");
  check(world.step(start, 0.0, rng).reward < 0.01,
        "swing-up: hanging earns almost nothing");
  const Step upright = world.step(vec({0.0, 0.0, 1.0, 0.0, 0.0}), 0.0, rng);
  checkNear(upright.reward, 1.0, 1e-12, "swing-up: upright earns 1");
  check(world.step(vec({0.999, 1.0, -1.0, 0.0, 0.0}), 1.0, rng).terminated,
        "swing-up: leaving the track ends the episode");
}

void testFourierFeatures() {
  const PointMass base;
  const FourierFeatures world(base, 16, 0.5, 3);
  const FourierFeatures same(base, 16, 0.5, 3);
  Rng a(10), b(10);
  const Vector s = world.reset(a);
  check(s.size() == 18 && world.stateDimension() == 18,
        "features: the state is the raw state plus the features");
  checkNear((world.raw(s) - base.reset(b)).norm(), 0.0, 0.0,
            "features: the raw state is kept");
  Rng c(10);
  checkNear((same.reset(c) - s).norm(), 0.0, 0.0,
            "features: the same seed gives the same features");
  check(s.tail(16).cwiseAbs().maxCoeff() <= std::sqrt(2.0 / 16.0),
        "features: bounded by sqrt(2 / K)");
}

// --- Statistics -------------------------------------------------------------

void testAggregates() {
  checkNear(stats::iqm({1, 2, 3, 4, 5, 6, 7, 8}), 4.5, 1e-12,
            "IQM drops a quarter at each end");
  checkNear(stats::iqm({100, 1, 2, 3, 4, 5, 6, 7, 8, -100}), 4.5, 1e-12,
            "IQM ignores outliers");
  checkNear(stats::iqm({3}), 3.0, 1e-12, "IQM of one value");
  checkNear(stats::median({3, 1, 2}), 2.0, 1e-12, "median, odd");
  checkNear(stats::median({4, 1, 2, 3}), 2.5, 1e-12, "median, even");
  checkNear(stats::mean({1, 2, 6}), 3.0, 1e-12, "mean");
  checkNear(stats::optimalityGap({0.5, 1.0, 1.5}), 0.5 / 3.0, 1e-12,
            "optimality gap counts only shortfalls");
}

void testBootstrap() {
  Rng rng(6);
  stats::TaskScores small(2), large(2);
  for (int i = 0; i < 10; ++i) {
    small[0].push_back(normal(rng));
    small[1].push_back(normal(rng) + 1.0);
  }
  for (int i = 0; i < 1000; ++i) {
    large[0].push_back(normal(rng));
    large[1].push_back(normal(rng) + 1.0);
  }
  const stats::Aggregate meanOf = [](const std::vector<double>& v) {
    return stats::mean(v);
  };
  const auto a = stats::bootstrap(small, meanOf, 1000, rng);
  const auto b = stats::bootstrap(large, meanOf, 1000, rng);
  check(a.lower <= a.estimate && a.estimate <= a.upper,
        "bootstrap interval contains the estimate");
  check(b.upper - b.lower < (a.upper - a.lower) / 3.0,
        "bootstrap interval shrinks with more runs");
  check(b.lower < 0.5 && 0.5 < b.upper,
        "bootstrap interval covers the true mean");
  // A task without variation has no uncertainty.
  const auto c = stats::bootstrap({{2.0, 2.0, 2.0}}, meanOf, 100, rng);
  checkNear(c.upper - c.lower, 0.0, 1e-12,
            "constant scores give a zero-width interval");
}

void testProfileAndImprovement() {
  Rng rng(7);
  const stats::TaskScores x = {{0.1, 0.5, 0.9}, {0.2, 0.6, 1.0}};
  const auto profile =
      stats::performanceProfile(x, {0.0, 0.3, 0.7, 1.0}, 200, rng);
  checkNear(profile[0].estimate, 1.0, 1e-12, "profile: all above 0");
  checkNear(profile[1].estimate, 2.0 / 3.0, 1e-12, "profile: 2 of 3 above");
  checkNear(profile[3].estimate, 0.0, 1e-12, "profile: none above 1");
  bool monotone = true;
  for (std::size_t i = 1; i < profile.size(); ++i)
    monotone = monotone && profile[i].estimate <= profile[i - 1].estimate;
  check(monotone, "profile is non-increasing");

  const stats::TaskScores better = {{2, 3, 4}, {2, 3, 4}};
  checkNear(stats::probabilityOfImprovement(better, x, 200, rng).estimate, 1.0,
            1e-12, "P(X > Y) = 1 if X always wins");
  checkNear(stats::probabilityOfImprovement(x, x, 200, rng).estimate, 0.5,
            1e-12, "P(X > X) = 0.5");
}

// --- Algorithms -------------------------------------------------------------

void testReinforceGradient() {
  // J(theta) = -((theta - 2)^2 + sigma^2): REINFORCE must climb to 2.
  Bandit bandit;
  Rng rng(8);
  ReinforceOptions options;
  options.rollouts = 50;
  options.stepSize = 0.1;
  Reinforce reinforce(1, options);
  for (int i = 0; i < 40; ++i)
    reinforce.update(bandit, rng);
  checkNear(reinforce.parameters()(0), 2.0, 0.11,
            "REINFORCE follows the analytic gradient");
}

void testAlgorithmsLearn() {
  PointMass world;
  std::vector<std::unique_ptr<Algorithm>> algorithms;
  algorithms.push_back(std::make_unique<FiniteDifference>(2));
  algorithms.push_back(std::make_unique<Reinforce>(2));
  algorithms.push_back(std::make_unique<Power>(2));
  algorithms.push_back(std::make_unique<CrossEntropy>(2));
  for (auto& algorithm : algorithms) {
    Rng rng(9);
    Rng evalRng(10);
    const double before = evaluate(world, algorithm->parameters(), 50, evalRng);
    std::size_t episodes = 0;
    for (int i = 0; i < 20; ++i)
      episodes += algorithm->update(world, rng);
    evalRng.seed(10);
    const double after = evaluate(world, algorithm->parameters(), 50, evalRng);
    check(after > -2.0 && after > before + 10.0,
          algorithm->name() + " learns the point mass (" +
              std::to_string(before) + " -> " + std::to_string(after) + ")");
    check(episodes >= 20 * 20, algorithm->name() + " reports its episodes");
  }
}

// --- Benchmark --------------------------------------------------------------

void testBenchmarkDeterminism() {
  const std::vector<AlgorithmSpec> algorithms = {
      {"PoWER", [](Eigen::Index d) { return std::make_unique<Power>(d); }},
      {"Cross-entropy",
       [](Eigen::Index d) { return std::make_unique<CrossEntropy>(d); }}};
  const CartPole cartPole;
  const PointMass pointMass;
  const std::vector<const World*> worlds = {&cartPole, &pointMass};
  BenchmarkConfig config;
  config.seeds = 3;
  config.updates = 3;
  config.evalEpisodes = 2;
  config.threads = 1;
  const auto serial = runBenchmark(algorithms, worlds, config);
  config.threads = 4;
  const auto parallel = runBenchmark(algorithms, worlds, config);
  bool same = serial.size() == parallel.size();
  for (std::size_t i = 0; same && i < serial.size(); ++i)
    same = serial[i].returns == parallel[i].returns &&
           serial[i].algorithm == parallel[i].algorithm &&
           serial[i].world == parallel[i].world;
  check(same, "results do not depend on the number of threads");
  check(serial.size() == 2 * 2 * 3 && serial[0].returns.size() == 4,
        "one run per (algorithm, world, seed), one return per checkpoint");
  // Runs 0 and 6: same world and seed, different algorithm. Both start from
  // theta = 0, so common evaluation episodes give identical first returns.
  checkNear(serial[0].returns[0], serial[6].returns[0], 0.0,
            "evaluation uses common random numbers across algorithms");
}

void testReference() {
  const PointMass world;
  ReferenceSearch search;
  search.updates = 30;
  const Reference reference = computeReference(world, 11, search);
  check(reference.best > reference.zero + 20.0,
        "reference: the search finds a much better policy");
  check(reference.bestTheta(0) < 0.0 && reference.bestTheta(1) < 0.0,
        "reference: the best policy is a PD controller");
  checkNear(normalize(reference.zero, reference), 0.0, 1e-12,
            "normalised score of doing nothing is 0");
  checkNear(normalize(reference.best, reference), 1.0, 1e-12,
            "normalised score of the reference is 1");
  const CartPole cartPole;
  checkNear(computeReference(cartPole, 11).best, 1000.0, 0.0,
            "reference: cart pole uses the known maximum");
}

} // namespace

int main() {
  const std::vector<std::pair<std::string, std::function<void()>>> tests = {
      {"rollout", testRollout},
      {"cart pole", testCartPole},
      {"double pole", testDoublePole},
      {"mountain car", testMountainCar},
      {"point mass", testPointMass},
      {"pendulum", testPendulum},
      {"acrobot", testAcrobot},
      {"cart-pole swing-up", testCartPoleSwingUp},
      {"Fourier features", testFourierFeatures},
      {"aggregates", testAggregates},
      {"bootstrap", testBootstrap},
      {"profile and improvement", testProfileAndImprovement},
      {"REINFORCE gradient", testReinforceGradient},
      {"algorithms learn", testAlgorithmsLearn},
      {"benchmark determinism", testBenchmarkDeterminism},
      {"reference", testReference},
  };
  for (const auto& [name, test] : tests) {
    const int before = failures;
    test();
    std::cout << (failures == before ? "[ OK ] " : "[FAIL] ") << name << '\n';
  }
  std::cout << failures << " failed check(s)\n";
  return failures == 0 ? 0 : 1;
}
