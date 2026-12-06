// Benchmark of the policy search algorithms on all worlds with a rigorous
// statistical evaluation. Prints a summary and writes all results as JSON.
//
// Usage: rleval [--seeds N] [--updates N] [--eval-episodes N] [--threads N]
//               [--tuning-seeds N] [--bootstrap N] [--out FILE] [--quick]

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <future>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <rleval/Benchmark.h>
#include <rleval/Rollout.h>
#include <rleval/Statistics.h>
#include <rleval/algorithms/CrossEntropy.h>
#include <rleval/algorithms/FiniteDifference.h>
#include <rleval/algorithms/Power.h>
#include <rleval/algorithms/Reinforce.h>
#include <rleval/worlds/Acrobot.h>
#include <rleval/worlds/CartPoleSwingUp.h>
#include <rleval/worlds/DoublePole.h>
#include <rleval/worlds/FourierFeatures.h>
#include <rleval/worlds/MountainCar.h>
#include <rleval/worlds/Pendulum.h>

using namespace rleval;

namespace {

struct Options {
  BenchmarkConfig config;
  /** Seeds per hyperparameter variant during tuning. */
  std::size_t tuningSeeds = 5;
  std::size_t bootstrap = 2000;
  std::string out = "results.json";
  ReferenceSearch reference;
};

/** An algorithm with the hyperparameter variants it is tuned over. */
struct Family {
  std::string name;
  std::vector<AlgorithmSpec> variants;
};

template <typename Algo, typename Opts>
AlgorithmSpec variant(const std::string& label, Opts settings) {
  return {label, [settings](Eigen::Index d) {
            return std::make_unique<Algo>(d, settings);
          }};
}

std::string format(double x) {
  std::ostringstream s;
  s << x;
  return s.str();
}

/**
 * The tuning grids: the two most important hyperparameters of every
 * algorithm; the exploration scale takes five values, the second parameter
 * three, so every algorithm gets the same tuning budget of 15 variants.
 */
std::vector<Family> families() {
  const std::vector<double> scales = {0.125, 0.5, 2.0, 8.0, 32.0};
  const std::vector<double> steps = {0.25, 1.0, 4.0};
  std::vector<Family> result(4);
  result[0].name = "Finite differences";
  result[1].name = "REINFORCE";
  result[2].name = "PoWER";
  result[3].name = "Cross-entropy";
  for (double a : scales)
    for (double b : steps) {
      FiniteDifferenceOptions fd;
      fd.perturbation = a;
      fd.stepSize = b;
      result[0].variants.push_back(variant<FiniteDifference>(
          "perturbation " + format(a) + ", step " + format(b), fd));
      ReinforceOptions re;
      re.actionNoise = a;
      re.stepSize = b;
      result[1].variants.push_back(variant<Reinforce>(
          "action noise " + format(a) + ", step " + format(b), re));
    }
  for (double a : scales) {
    for (double beta : {1.0, 5.0, 25.0}) {
      PowerOptions po;
      po.exploration = a;
      po.beta = beta;
      result[2].variants.push_back(variant<Power>(
          "exploration " + format(a) + ", beta " + format(beta), po));
    }
    for (std::size_t elites :
         {std::size_t{2}, std::size_t{5}, std::size_t{10}}) {
      CrossEntropyOptions ce;
      ce.initialStd = a;
      ce.elites = elites;
      result[3].variants.push_back(variant<CrossEntropy>(
          "initial std " + format(a) + ", elites " + std::to_string(elites),
          ce));
    }
  }
  return result;
}

[[noreturn]] void usage(const char* program) {
  std::cerr << "usage: " << program
            << " [--seeds N] [--updates N] [--eval-episodes N] [--threads N]"
               " [--tuning-seeds N] [--bootstrap N] [--out FILE] [--quick]\n";
  std::exit(2);
}

Options parse(int argc, char* argv[]) {
  Options o;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    auto value = [&]() -> std::size_t {
      if (i + 1 >= argc)
        usage(argv[0]);
      return std::stoul(argv[++i]);
    };
    if (arg == "--seeds")
      o.config.seeds = value();
    else if (arg == "--updates")
      o.config.updates = value();
    else if (arg == "--eval-episodes")
      o.config.evalEpisodes = value();
    else if (arg == "--threads")
      o.config.threads = value();
    else if (arg == "--tuning-seeds")
      o.tuningSeeds = value();
    else if (arg == "--bootstrap")
      o.bootstrap = value();
    else if (arg == "--out" && i + 1 < argc)
      o.out = argv[++i];
    else if (arg == "--quick") {
      o.config.seeds = 5;
      o.config.updates = 15;
      o.tuningSeeds = 2;
      o.bootstrap = 200;
      o.reference.updates = 30;
    } else
      usage(argv[0]);
  }
  if (o.config.seeds < 2 || o.tuningSeeds < 1 || o.config.updates < 1 ||
      o.config.evalEpisodes < 1)
    usage(argv[0]);
  return o;
}

// --- Minimal JSON output ----------------------------------------------------

std::string number(double x) {
  if (!std::isfinite(x))
    return "null";
  std::ostringstream s;
  s << std::setprecision(6) << x;
  return s.str();
}

std::string quote(const std::string& text) { return '"' + text + '"'; }

template <typename T, typename F>
std::string array(const std::vector<T>& values, F format) {
  std::string s = "[";
  for (std::size_t i = 0; i < values.size(); ++i)
    s += (i ? "," : "") + format(values[i]);
  return s + "]";
}

std::string numbers(const std::vector<double>& values) {
  return array(values, number);
}

std::string interval(const stats::Interval& i) {
  return "[" + number(i.estimate) + "," + number(i.lower) + "," +
         number(i.upper) + "]";
}

std::string vectorJson(const Vector& v) {
  return numbers(std::vector<double>(v.data(), v.data() + v.size()));
}

/** One recorded episode: rows of (raw state..., action). */
std::string trajectory(const World& world, Eigen::Index rawDimension,
                       const Vector& theta, std::uint64_t seed) {
  Rng rng(seed);
  std::vector<std::string> rows;
  rollout(world, linearPolicy(theta), rng,
          [&](const Vector& state, double action, double) {
            std::vector<double> row(state.data(), state.data() + rawDimension);
            row.push_back(action);
            rows.push_back(numbers(row));
          });
  return "[" + [&] {
    std::string s;
    for (std::size_t i = 0; i < rows.size(); ++i)
      s += (i ? "," : "") + rows[i];
    return s;
  }() + "]";
}

} // namespace

int main(int argc, char* argv[]) {
  const Options options = parse(argc, argv);
  const BenchmarkConfig& config = options.config;

  // Familiar control tasks. The two swing-ups need a nonlinear controller,
  // so their policies are linear in 128 random Fourier features of the state
  // (plus the state itself); the others use the state alone.
  constexpr Eigen::Index features = 128;
  constexpr double bandwidth = 0.5;
  const Pendulum pendulumRaw;
  const CartPoleSwingUp swingUpRaw;
  const FourierFeatures pendulum(pendulumRaw, features, bandwidth, 1);
  const FourierFeatures swingUp(swingUpRaw, features, bandwidth, 2);
  const Acrobot acrobot;
  const MountainCar mountainCar;
  const DoublePole doublePole;
  const std::vector<const World*> worlds = {&pendulum, &acrobot, &swingUp,
                                            &mountainCar, &doublePole};
  const std::vector<Eigen::Index> rawDimensions = {
      pendulumRaw.stateDimension(), acrobot.stateDimension(),
      swingUpRaw.stateDimension(), mountainCar.stateDimension(),
      doublePole.stateDimension()};
  const std::vector<Family> grid = families();
  const std::size_t A = grid.size(), W = worlds.size();

  const auto start = std::chrono::steady_clock::now();
  std::cerr << "Computing reference returns...\n";
  std::vector<std::future<Reference>> pending;
  for (const World* world : worlds)
    pending.push_back(std::async(std::launch::async, [&, world] {
      return computeReference(*world, config.baseSeed, options.reference);
    }));
  std::vector<Reference> references;
  for (auto& p : pending)
    references.push_back(p.get());

  const auto progress = [](std::size_t done, std::size_t total) {
    std::cerr << "\r  " << done << "/" << total << std::flush;
  };
  // Mean normalised score over all checkpoints after the first update:
  // the area under the learning curve, i.e. sample efficiency.
  const auto areaUnderCurve = [&](const Run& run) {
    double sum = 0.0;
    for (std::size_t k = 1; k < run.returns.size(); ++k)
      sum += normalize(run.returns[k], references[run.world]);
    return sum / static_cast<double>(run.returns.size() - 1);
  };

  // Tuning: every variant on separate seeds; the variant with the highest
  // IQM of the area under the curve over all worlds wins.
  std::vector<AlgorithmSpec> variants;
  for (const Family& family : grid)
    variants.insert(variants.end(), family.variants.begin(),
                    family.variants.end());
  BenchmarkConfig tuningConfig = config;
  tuningConfig.seeds = options.tuningSeeds;
  tuningConfig.baseSeed = config.baseSeed + 1000000;
  std::cerr << "Tuning: " << variants.size() * W * tuningConfig.seeds
            << " runs...\n";
  const auto tuningRuns =
      runBenchmark(variants, worlds, tuningConfig, progress);
  std::vector<std::vector<double>> tuningAuc(variants.size());
  for (const Run& run : tuningRuns)
    tuningAuc[run.algorithm].push_back(areaUnderCurve(run));
  std::vector<AlgorithmSpec> algorithms;
  std::vector<std::size_t> chosen;
  std::vector<std::vector<double>> tuningScores(A);
  for (std::size_t a = 0, offset = 0; a < A; ++a) {
    std::size_t best = 0;
    for (std::size_t v = 0; v < grid[a].variants.size(); ++v) {
      tuningScores[a].push_back(stats::iqm(tuningAuc[offset + v]));
      if (tuningScores[a][v] > tuningScores[a][best])
        best = v;
    }
    chosen.push_back(best);
    algorithms.push_back({grid[a].name, grid[a].variants[best].make});
    offset += grid[a].variants.size();
  }

  std::cerr << "\nEvaluating: " << A * W * config.seeds << " runs...\n";
  const auto runs = runBenchmark(algorithms, worlds, config, progress);
  std::cerr << "\nComputing statistics...\n";

  // scores[a][w][s] at checkpoint k
  auto scoresAt = [&](std::size_t a, std::size_t k) {
    stats::TaskScores scores(W);
    for (const Run& run : runs)
      if (run.algorithm == a)
        scores[run.world].push_back(
            normalize(run.returns.at(k), references[run.world]));
    return scores;
  };
  const std::size_t last = config.updates;
  Rng rng(deriveSeed(config.baseSeed, 99));

  std::vector<stats::TaskScores> finals;
  for (std::size_t a = 0; a < A; ++a)
    finals.push_back(scoresAt(a, last));

  std::ostringstream json;
  json << "{\n\"config\":{\"seeds\":" << config.seeds
       << ",\"updates\":" << config.updates
       << ",\"evalEpisodes\":" << config.evalEpisodes
       << ",\"bootstrap\":" << options.bootstrap
       << ",\"baseSeed\":" << config.baseSeed << "},\n";

  json << "\"algorithms\":"
       << array(algorithms,
                [](const AlgorithmSpec& s) { return quote(s.name); })
       << ",\n\"tuning\":{\"seeds\":" << options.tuningSeeds
       << ",\"algorithms\":[";
  for (std::size_t a = 0; a < A; ++a)
    json << (a ? ",\n" : "\n") << "{\"variants\":"
         << array(grid[a].variants,
                  [](const AlgorithmSpec& v) { return quote(v.name); })
         << ",\"scores\":" << numbers(tuningScores[a])
         << ",\"chosen\":" << chosen[a] << "}";
  json << "]},\n\"worlds\":[";
  for (std::size_t w = 0; w < W; ++w) {
    json << (w ? "," : "") << "{\"name\":" << quote(worlds[w]->name())
         << ",\"zero\":" << number(references[w].zero)
         << ",\"best\":" << number(references[w].best)
         << ",\"parameters\":" << worlds[w]->stateDimension()
         << ",\"stateDimension\":" << rawDimensions[w]
         << ",\"maxSteps\":" << worlds[w]->maxSteps() << "}";
  }
  json << "],\n";

  // Final scores: aggregates with intervals, overall and per world.
  const std::map<std::string, stats::Aggregate> aggregates = {
      {"iqm", [](const std::vector<double>& v) { return stats::iqm(v); }},
      {"mean", [](const std::vector<double>& v) { return stats::mean(v); }},
      {"median", [](const std::vector<double>& v) { return stats::median(v); }},
      {"optimalityGap",
       [](const std::vector<double>& v) { return stats::optimalityGap(v); }},
  };
  json << "\"final\":[";
  std::vector<stats::Interval> overallIqm;
  for (std::size_t a = 0; a < A; ++a) {
    json << (a ? ",\n" : "\n") << "{";
    bool first = true;
    for (const auto& [name, f] : aggregates) {
      const auto i = stats::bootstrap(finals[a], f, options.bootstrap, rng);
      if (name == "iqm")
        overallIqm.push_back(i);
      json << (first ? "" : ",") << quote(name) << ":" << interval(i);
      first = false;
    }
    json << ",\"perWorld\":[";
    for (std::size_t w = 0; w < W; ++w)
      json << (w ? "," : "")
           << interval(stats::bootstrap({finals[a][w]}, aggregates.at("iqm"),
                                        options.bootstrap, rng));
    json << "],\"scores\":" << array(finals[a], numbers) << "}";
  }
  json << "],\n";

  // Sample efficiency: area under the learning curve of every run.
  json << "\"efficiency\":[";
  for (std::size_t a = 0; a < A; ++a) {
    stats::TaskScores auc(W);
    for (const Run& run : runs)
      if (run.algorithm == a)
        auc[run.world].push_back(areaUnderCurve(run));
    json << (a ? ",\n" : "\n") << "{\"iqm\":"
         << interval(stats::bootstrap(auc, aggregates.at("iqm"),
                                      options.bootstrap, rng))
         << ",\"perWorld\":[";
    for (std::size_t w = 0; w < W; ++w)
      json << (w ? "," : "")
           << interval(stats::bootstrap({auc[w]}, aggregates.at("iqm"),
                                        options.bootstrap, rng));
    json << "],\"scores\":" << array(auc, numbers) << "}";
  }
  json << "],\n";

  // Learning curves: IQM of the normalised score over all runs (and per
  // world) against training episodes.
  const std::size_t curveReplicates =
      std::max<std::size_t>(100, options.bootstrap / 4);
  json << "\"curves\":[";
  for (std::size_t a = 0; a < A; ++a) {
    const Run* example = nullptr;
    for (const Run& run : runs)
      if (run.algorithm == a)
        example = &run;
    std::vector<std::string> all;
    std::vector<std::vector<std::string>> perWorld(W);
    for (std::size_t k = 0; k <= last; ++k) {
      const auto scores = scoresAt(a, k);
      all.push_back(interval(stats::bootstrap(scores, aggregates.at("iqm"),
                                              curveReplicates, rng)));
      for (std::size_t w = 0; w < W; ++w)
        perWorld[w].push_back(interval(stats::bootstrap(
            {scores[w]}, aggregates.at("iqm"), curveReplicates, rng)));
    }
    auto join = [](const std::vector<std::string>& items) {
      std::string s = "[";
      for (std::size_t i = 0; i < items.size(); ++i)
        s += (i ? "," : "") + items[i];
      return s + "]";
    };
    json << (a ? ",\n" : "\n") << "{\"episodes\":"
         << array(example->episodes,
                  [](std::size_t e) { return std::to_string(e); })
         << ",\"all\":" << join(all) << ",\"perWorld\":[";
    for (std::size_t w = 0; w < W; ++w)
      json << (w ? "," : "") << join(perWorld[w]);
    json << "]}";
  }
  json << "],\n";

  // Performance profiles of the final scores.
  std::vector<double> taus;
  for (int i = 0; i <= 44; ++i)
    taus.push_back(-0.05 + 0.025 * i);
  json << "\"profiles\":{\"tau\":" << numbers(taus) << ",\"fraction\":[";
  for (std::size_t a = 0; a < A; ++a)
    json << (a ? "," : "")
         << array(stats::performanceProfile(finals[a], taus, options.bootstrap,
                                            rng),
                  interval);
  json << "]},\n";

  // Probability of improvement for every ordered pair.
  json << "\"improvement\":[";
  bool firstPair = true;
  for (std::size_t x = 0; x < A; ++x)
    for (std::size_t y = 0; y < A; ++y) {
      if (x == y)
        continue;
      json << (firstPair ? "" : ",") << "{\"x\":" << x << ",\"y\":" << y
           << ",\"p\":"
           << interval(stats::probabilityOfImprovement(finals[x], finals[y],
                                                       options.bootstrap, rng))
           << "}";
      firstPair = false;
    }
  json << "],\n";

  // Example episodes for animations: the do-nothing policy and the run with
  // the median final score of the method with the best IQM on that task
  // (typical, not cherry-picked).
  json << "\"episodes\":{\"worlds\":[";
  for (std::size_t w = 0; w < W; ++w) {
    std::size_t leader = 0;
    for (std::size_t a = 1; a < A; ++a)
      if (stats::iqm(finals[a][w]) > stats::iqm(finals[leader][w]))
        leader = a;
    std::vector<const Run*> candidates;
    for (const Run& run : runs)
      if (run.algorithm == leader && run.world == w)
        candidates.push_back(&run);
    std::sort(candidates.begin(), candidates.end(),
              [](const Run* l, const Run* r) {
                return l->returns.back() < r->returns.back();
              });
    const Run* median = candidates[(candidates.size() - 1) / 2];
    const std::uint64_t seed = deriveSeed(config.baseSeed, 7);
    json << (w ? ",\n" : "\n") << "{\"algorithm\":" << leader
         << ",\"seed\":" << median->seed
         << ",\"theta\":" << vectorJson(median->theta) << ",\"untrained\":"
         << trajectory(*worlds[w], rawDimensions[w],
                       Vector::Zero(worlds[w]->stateDimension()), seed)
         << ",\"trained\":"
         << trajectory(*worlds[w], rawDimensions[w], median->theta, seed)
         << "}";
  }
  json << "]}\n}\n";

  std::ofstream(options.out) << json.str();

  // Summary.
  const double seconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - start)
          .count();
  std::printf("\nNormalised final score (0 = do nothing, 1 = reference), "
              "IQM with 95%% CI over %zu seeds\n\n",
              config.seeds);
  std::printf("%-20s %-24s", "Algorithm", "All worlds");
  for (const World* world : worlds)
    std::printf(" %-24s", world->name().c_str());
  std::printf("\n");
  for (std::size_t a = 0; a < A; ++a) {
    auto cell = [](const stats::Interval& i) {
      char buffer[64];
      std::snprintf(buffer, sizeof buffer, "%.2f [%.2f, %.2f]", i.estimate,
                    i.lower, i.upper);
      return std::string(buffer);
    };
    std::printf("%-20s %-24s", algorithms[a].name.c_str(),
                cell(overallIqm[a]).c_str());
    for (std::size_t w = 0; w < W; ++w)
      std::printf(" %-24s",
                  cell(stats::bootstrap({finals[a][w]}, aggregates.at("iqm"),
                                        options.bootstrap, rng))
                      .c_str());
    std::printf("\n");
  }
  std::printf("\nTuned hyperparameters (%zu seeds per variant):\n",
              options.tuningSeeds);
  for (std::size_t a = 0; a < A; ++a)
    std::printf("  %-20s %s\n", grid[a].name.c_str(),
                grid[a].variants[chosen[a]].name.c_str());
  std::printf("\nReferences (return of do-nothing / best):");
  for (std::size_t w = 0; w < W; ++w)
    std::printf("  %s %.1f / %.1f", worlds[w]->name().c_str(),
                references[w].zero, references[w].best);
  std::printf("\nWrote %s in %.1f s\n", options.out.c_str(), seconds);
  return 0;
}
