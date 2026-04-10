#include "TreeMetricsExtractor.h"
#include "TreeMetricsSupport.h"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

std::optional<double> ParseGroundZ(const char* raw_ground_z) {
  char* parse_end = nullptr;
  const double ground_z = std::strtod(raw_ground_z, &parse_end);
  if (parse_end == raw_ground_z || *parse_end != '\0' || !std::isfinite(ground_z)) {
    throw std::invalid_argument("ground_z must be a finite number");
  }
  return ground_z;
}

void PrintUsage(const char* executable_name) {
  std::cout << "Usage: " << executable_name << " [tree.pcd|tree.las|tree.laz] [ground_z]\n";
  std::cout << "  no arguments: run the synthetic single-tree demo\n";
  std::cout << "  with file    : load a real point cloud and extract metrics\n";
}

}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc > 1) {
      const std::string first_argument = argv[1];
      if (first_argument == "--help" || first_argument == "-h") {
        PrintUsage(argv[0]);
        return 0;
      }
    }

    if (argc > 3) {
      throw std::invalid_argument("too many command line arguments");
    }

    forestry::TreeMetricsExtractorOptions options;
    options.voxel_leaf_size = 0.08F;
    options.min_points_after_filter = 32U;

    forestry::TreeMetricsExtractor extractor(options);

    forestry::TreeMetricsExtractor::CloudPtr cloud;
    std::optional<double> ground_z;
    std::string source = "synthetic-demo";

    if (argc >= 2) {
      source = argv[1];
      cloud = forestry::LoadPointCloud(source);
    } else {
      cloud = forestry::CreateSyntheticTreeCloud();
      ground_z = 0.0;
    }

    if (argc == 3) {
      ground_z = ParseGroundZ(argv[2]);
    }

    const forestry::TreeMetrics metrics = extractor.extract(cloud, ground_z);
    if (!metrics.valid) {
      std::cerr << "Metric extraction failed: " << metrics.message << '\n';
      return 1;
    }

    std::cout << forestry::FormatMetricsSummary(source, metrics);
    return 0;
  } catch (const std::invalid_argument& error) {
    std::cerr << "Invalid argument: " << error.what() << '\n';
    PrintUsage(argv[0]);
    return 1;
  } catch (const std::runtime_error& error) {
    std::cerr << "Runtime error: " << error.what() << '\n';
    return 1;
  }
}
