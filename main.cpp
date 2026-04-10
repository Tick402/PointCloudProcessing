#include "TreeMetricsExtractor.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>

#include <pcl/io/pcd_io.h>

#ifdef TREE_METRICS_WITH_PDAL
#include <pdal/Options.hpp>
#include <pdal/PointTable.hpp>
#include <pdal/PointView.hpp>
#include <pdal/io/LasReader.hpp>
#endif

namespace {

constexpr double kPi = 3.14159265358979323846;

forestry::TreeMetricsExtractor::CloudPtr CreateSyntheticTreeCloud() {
  using CloudT = forestry::TreeMetricsExtractor::CloudT;
  using PointT = forestry::TreeMetricsExtractor::PointT;

  forestry::TreeMetricsExtractor::CloudPtr cloud(new CloudT);
  cloud->reserve(5600);

  std::mt19937 rng(42U);
  std::uniform_real_distribution<double> unit_dist(0.0, 1.0);
  std::uniform_real_distribution<double> angle_dist(0.0, 2.0 * kPi);
  std::normal_distribution<double> jitter_dist(0.0, 0.015);

  const double trunk_radius = 0.18;
  const double trunk_height = 8.0;
  for (std::uint32_t i = 0; i < 1600; ++i) {
    const double theta = angle_dist(rng);
    const double radius = trunk_radius * std::sqrt(unit_dist(rng));
    const double z = trunk_height * unit_dist(rng);

    cloud->push_back(PointT{
        static_cast<float>(radius * std::cos(theta) + jitter_dist(rng)),
        static_cast<float>(radius * std::sin(theta) + jitter_dist(rng)),
        static_cast<float>(z + jitter_dist(rng))});
  }

  const double crown_center_z = 10.6;
  const double radius_x = 2.4;
  const double radius_y = 2.1;
  const double radius_z = 2.7;
  for (std::uint32_t i = 0; i < 4000; ++i) {
    const double theta = angle_dist(rng);
    const double phi = std::acos(1.0 - 2.0 * unit_dist(rng));
    const double radius = std::cbrt(unit_dist(rng));

    const double x = radius_x * radius * std::sin(phi) * std::cos(theta);
    const double y = radius_y * radius * std::sin(phi) * std::sin(theta);
    const double z = radius_z * radius * std::cos(phi);

    cloud->push_back(PointT{
        static_cast<float>(x + jitter_dist(rng)),
        static_cast<float>(y + jitter_dist(rng)),
        static_cast<float>(crown_center_z + z + jitter_dist(rng))});
  }

  cloud->width = static_cast<std::uint32_t>(cloud->size());
  cloud->height = 1U;
  cloud->is_dense = true;
  return cloud;
}

std::string ToLowerExtension(const std::filesystem::path& path) {
  std::string extension = path.extension().string();
  std::transform(extension.begin(), extension.end(), extension.begin(),
                 [](unsigned char character) {
                   return static_cast<char>(std::tolower(character));
                 });
  return extension;
}

forestry::TreeMetricsExtractor::CloudPtr LoadPcdCloud(
    const std::filesystem::path& path) {
  using CloudT = forestry::TreeMetricsExtractor::CloudT;
  using PointT = forestry::TreeMetricsExtractor::PointT;

  forestry::TreeMetricsExtractor::CloudPtr cloud(new CloudT);
  if (pcl::io::loadPCDFile<PointT>(path.string(), *cloud) != 0) {
    throw std::runtime_error("failed to load PCD file: " + path.string());
  }

  cloud->width = static_cast<std::uint32_t>(cloud->size());
  cloud->height = 1U;
  return cloud;
}

#ifdef TREE_METRICS_WITH_PDAL
forestry::TreeMetricsExtractor::CloudPtr LoadLasCloud(
    const std::filesystem::path& path) {
  using CloudT = forestry::TreeMetricsExtractor::CloudT;
  using PointT = forestry::TreeMetricsExtractor::PointT;

  pdal::Options options;
  options.add("filename", path.string());

  pdal::LasReader reader;
  reader.setOptions(options);

  pdal::PointTable table;
  reader.prepare(table);
  const pdal::PointViewSet views = reader.execute(table);

  forestry::TreeMetricsExtractor::CloudPtr cloud(new CloudT);
  std::size_t total_points = 0;
  for (const auto& view : views) {
    total_points += view->size();
  }
  cloud->reserve(total_points);

  for (const auto& view : views) {
    for (pdal::PointId id = 0; id < view->size(); ++id) {
      cloud->push_back(PointT{
          static_cast<float>(view->getFieldAs<double>(pdal::Dimension::Id::X, id)),
          static_cast<float>(view->getFieldAs<double>(pdal::Dimension::Id::Y, id)),
          static_cast<float>(view->getFieldAs<double>(pdal::Dimension::Id::Z, id))});
    }
  }

  cloud->width = static_cast<std::uint32_t>(cloud->size());
  cloud->height = 1U;
  cloud->is_dense = true;
  return cloud;
}
#endif

forestry::TreeMetricsExtractor::CloudPtr LoadPointCloud(
    const std::string& input_path) {
  const std::filesystem::path path(input_path);
  if (!std::filesystem::exists(path)) {
    throw std::runtime_error("input file does not exist: " + path.string());
  }

  const std::string extension = ToLowerExtension(path);
  if (extension == ".pcd") {
    return LoadPcdCloud(path);
  }
#ifdef TREE_METRICS_WITH_PDAL
  if (extension == ".las" || extension == ".laz") {
    return LoadLasCloud(path);
  }
#else
  if (extension == ".las" || extension == ".laz") {
    throw std::runtime_error(
        "LAS/LAZ support is not enabled in this build. Install libpdal in pixi and rebuild.");
  }
#endif

  throw std::runtime_error("unsupported file extension: " + extension);
}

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

void PrintMetrics(const std::string& source, const forestry::TreeMetrics& metrics) {
  std::cout << std::fixed << std::setprecision(3);
  std::cout << "Tree metrics extracted successfully\n";
  std::cout << "Source          : " << source << '\n';
  std::cout << "Original points : " << metrics.original_point_count << '\n';
  std::cout << "Filtered points : " << metrics.filtered_point_count << '\n';
  std::cout << "Ground elevation: " << metrics.ground_z << " m\n";
  std::cout << "Tree height     : " << metrics.height << " m\n";
  std::cout << "Crown width     : " << metrics.crown_width << " m\n";
  std::cout << "Crown area      : " << metrics.crown_area << " m^2\n";
  std::cout << "Z range         : [" << metrics.min_z << ", " << metrics.max_z << "] m\n";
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
      cloud = LoadPointCloud(source);
    } else {
      cloud = CreateSyntheticTreeCloud();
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

    PrintMetrics(source, metrics);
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
