#ifndef TREE_METRICS_EXTRACTOR_H_
#define TREE_METRICS_EXTRACTOR_H_

#include <cstddef>
#include <optional>
#include <string>

#include <pcl/point_cloud.h>
#include <pcl/point_types.h>

namespace forestry {

struct TreeMetrics {
  double height{0.0};
  double crown_width{0.0};
  double crown_area{0.0};
  double min_z{0.0};
  double max_z{0.0};
  double ground_z{0.0};
  bool valid{false};
  std::size_t original_point_count{0};
  std::size_t filtered_point_count{0};
  std::string message;
};

struct TreeMetricsExtractorOptions {
  float voxel_leaf_size{0.05F};
  std::size_t min_points_after_filter{16};
};

class TreeMetricsExtractor {
 public:
  using PointT = pcl::PointXYZ;
  using CloudT = pcl::PointCloud<PointT>;
  using CloudPtr = CloudT::Ptr;
  using CloudConstPtr = CloudT::ConstPtr;

  explicit TreeMetricsExtractor(TreeMetricsExtractorOptions options = {});

  void setOptions(TreeMetricsExtractorOptions options);
  const TreeMetricsExtractorOptions& options() const noexcept;

  TreeMetrics extract(const CloudConstPtr& input_cloud,
                      std::optional<double> ground_z = std::nullopt) const;

 private:
  CloudPtr preprocess(const CloudConstPtr& input_cloud) const;

  static bool hasFiniteLeafSize(float leaf_size) noexcept;
  static double computeDiameter(const CloudT& hull_cloud);
  static double computePolygonArea(const CloudT& hull_cloud);

  TreeMetricsExtractorOptions options_;
};

}  // namespace forestry

#endif  // TREE_METRICS_EXTRACTOR_H_
