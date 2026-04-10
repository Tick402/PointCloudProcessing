#include "TreeMetricsSupport.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <random>
#include <sstream>
#include <stdexcept>

#include <pcl/io/pcd_io.h>

#ifdef TREE_METRICS_WITH_PDAL
#include <pdal/Options.hpp>
#include <pdal/PointTable.hpp>
#include <pdal/PointView.hpp>
#include <pdal/io/LasReader.hpp>
#endif

namespace forestry {
namespace {

constexpr double kPi = 3.14159265358979323846;

std::string ToLowerExtension(const std::filesystem::path& path) {
  std::string extension = path.extension().string();
  std::transform(extension.begin(), extension.end(), extension.begin(),
                 [](unsigned char character) {
                   return static_cast<char>(std::tolower(character));
                 });
  return extension;
}

TreeMetricsExtractor::CloudPtr LoadPcdCloud(const std::filesystem::path& path) {
  using CloudT = TreeMetricsExtractor::CloudT;
  using PointT = TreeMetricsExtractor::PointT;

  TreeMetricsExtractor::CloudPtr cloud(new CloudT);
  if (pcl::io::loadPCDFile<PointT>(path.string(), *cloud) != 0) {
    throw std::runtime_error("failed to load PCD file: " + path.string());
  }

  cloud->width = static_cast<std::uint32_t>(cloud->size());
  cloud->height = 1U;
  return cloud;
}

#ifdef TREE_METRICS_WITH_PDAL
TreeMetricsExtractor::CloudPtr LoadLasCloud(const std::filesystem::path& path) {
  using CloudT = TreeMetricsExtractor::CloudT;
  using PointT = TreeMetricsExtractor::PointT;

  pdal::Options options;
  options.add("filename", path.string());

  pdal::LasReader reader;
  reader.setOptions(options);

  pdal::PointTable table;
  reader.prepare(table);
  const pdal::PointViewSet views = reader.execute(table);

  TreeMetricsExtractor::CloudPtr cloud(new CloudT);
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

}  // namespace

TreeMetricsExtractor::CloudPtr CreateSyntheticTreeCloud() {
  using CloudT = TreeMetricsExtractor::CloudT;
  using PointT = TreeMetricsExtractor::PointT;

  TreeMetricsExtractor::CloudPtr cloud(new CloudT);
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

TreeMetricsExtractor::CloudPtr LoadPointCloud(const std::string& input_path) {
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

std::string FormatMetricsSummary(const std::string& source,
                                 const TreeMetrics& metrics) {
  std::ostringstream output;
  output << std::fixed << std::setprecision(3);
  output << "Tree metrics extracted successfully\n";
  output << "Source          : " << source << '\n';
  output << "Original points : " << metrics.original_point_count << '\n';
  output << "Filtered points : " << metrics.filtered_point_count << '\n';
  output << "Ground elevation: " << metrics.ground_z << " m\n";
  output << "Tree height     : " << metrics.height << " m\n";
  output << "Crown width     : " << metrics.crown_width << " m\n";
  output << "Crown area      : " << metrics.crown_area << " m^2\n";
  output << "Z range         : [" << metrics.min_z << ", " << metrics.max_z << "] m\n";
  return output.str();
}

}  // namespace forestry
