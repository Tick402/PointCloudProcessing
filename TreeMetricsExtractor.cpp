#include "TreeMetricsExtractor.h"

#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include <Eigen/Core>

#include <pcl/common/common.h>
#include <pcl/filters/filter.h>
#include <pcl/filters/voxel_grid.h>
#include <pcl/surface/convex_hull.h>

namespace forestry {

namespace {

constexpr double kMinimumHeightTolerance = 1e-9;

}  // namespace

TreeMetricsExtractor::TreeMetricsExtractor(TreeMetricsExtractorOptions options) {
  setOptions(options);
}

void TreeMetricsExtractor::setOptions(TreeMetricsExtractorOptions options) {
  if (!hasFiniteLeafSize(options.voxel_leaf_size)) {
    throw std::invalid_argument("voxel_leaf_size must be finite and positive");
  }
  if (options.min_points_after_filter < 3U) {
    throw std::invalid_argument("min_points_after_filter must be at least 3");
  }
  options_ = options;
}

const TreeMetricsExtractorOptions& TreeMetricsExtractor::options() const noexcept {
  return options_;
}

TreeMetrics TreeMetricsExtractor::extract(const CloudConstPtr& input_cloud,
                                          std::optional<double> ground_z) const {
  TreeMetrics metrics;

  if (!input_cloud) {
    metrics.message = "input cloud is null";
    return metrics;
  }

  metrics.original_point_count = input_cloud->size();
  if (input_cloud->empty()) {
    metrics.message = "input cloud is empty";
    return metrics;
  }

  const CloudPtr filtered_cloud = preprocess(input_cloud);
  metrics.filtered_point_count = filtered_cloud->size();
  if (filtered_cloud->size() < options_.min_points_after_filter) {
    metrics.message = "not enough points after preprocessing";
    return metrics;
  }

  PointT min_point;
  PointT max_point;
  pcl::getMinMax3D(*filtered_cloud, min_point, max_point);

  metrics.min_z = static_cast<double>(min_point.z);
  metrics.max_z = static_cast<double>(max_point.z);
  metrics.ground_z = ground_z.value_or(metrics.min_z);
  metrics.height = metrics.max_z - metrics.ground_z;

  if (metrics.height < kMinimumHeightTolerance) {
    metrics.message = "computed height is non-positive";
    return metrics;
  }

  CloudPtr projected_cloud(new CloudT);
  projected_cloud->reserve(filtered_cloud->size());
  for (const auto& point : filtered_cloud->points) {
    projected_cloud->push_back(PointT{point.x, point.y, 0.0F});
  }

  pcl::ConvexHull<PointT> convex_hull;
  convex_hull.setInputCloud(projected_cloud);
  convex_hull.setDimension(2);

  CloudT hull_cloud;
  std::vector<pcl::Vertices> polygons;
  convex_hull.reconstruct(hull_cloud, polygons);

  if (hull_cloud.size() < 3U) {
    metrics.message = "convex hull requires at least 3 projected points";
    return metrics;
  }

  metrics.crown_area = computePolygonArea(hull_cloud);
  metrics.crown_width = computeDiameter(hull_cloud);

  if (!std::isfinite(metrics.crown_area) || metrics.crown_area <= 0.0) {
    metrics.message = "invalid crown area";
    return metrics;
  }
  if (!std::isfinite(metrics.crown_width) || metrics.crown_width <= 0.0) {
    metrics.message = "invalid crown width";
    return metrics;
  }

  metrics.valid = true;
  metrics.message = "ok";
  return metrics;
}

TreeMetricsExtractor::CloudPtr TreeMetricsExtractor::preprocess(
    const CloudConstPtr& input_cloud) const {
  CloudPtr finite_cloud(new CloudT);
  std::vector<int> index_mapping;
  pcl::removeNaNFromPointCloud(*input_cloud, *finite_cloud, index_mapping);

  if (finite_cloud->empty()) {
    return finite_cloud;
  }

  pcl::VoxelGrid<PointT> voxel_grid;
  voxel_grid.setInputCloud(finite_cloud);
  voxel_grid.setLeafSize(options_.voxel_leaf_size, options_.voxel_leaf_size,
                         options_.voxel_leaf_size);

  CloudPtr filtered_cloud(new CloudT);
  voxel_grid.filter(*filtered_cloud);
  return filtered_cloud;
}

bool TreeMetricsExtractor::hasFiniteLeafSize(float leaf_size) noexcept {
  return std::isfinite(leaf_size) && leaf_size > 0.0F;
}

double TreeMetricsExtractor::computeDiameter(const CloudT& hull_cloud) {
  double max_distance_sq = 0.0;
  for (std::size_t i = 0; i < hull_cloud.size(); ++i) {
    const Eigen::Vector2d a(hull_cloud.points[i].x, hull_cloud.points[i].y);
    for (std::size_t j = i + 1; j < hull_cloud.size(); ++j) {
      const Eigen::Vector2d b(hull_cloud.points[j].x, hull_cloud.points[j].y);
      max_distance_sq = std::max(max_distance_sq, (a - b).squaredNorm());
    }
  }
  return std::sqrt(max_distance_sq);
}

double TreeMetricsExtractor::computePolygonArea(const CloudT& hull_cloud) {
  if (hull_cloud.size() < 3U) {
    return 0.0;
  }

  double signed_area = 0.0;
  for (std::size_t i = 0; i < hull_cloud.size(); ++i) {
    const PointT& current = hull_cloud.points[i];
    const PointT& next = hull_cloud.points[(i + 1U) % hull_cloud.size()];
    signed_area += static_cast<double>(current.x) * static_cast<double>(next.y) -
                   static_cast<double>(next.x) * static_cast<double>(current.y);
  }
  return 0.5 * std::abs(signed_area);
}

}  // namespace forestry
