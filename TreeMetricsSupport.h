#ifndef TREE_METRICS_SUPPORT_H_
#define TREE_METRICS_SUPPORT_H_

#include <string>

#include "TreeMetricsExtractor.h"

namespace forestry {

TreeMetricsExtractor::CloudPtr CreateSyntheticTreeCloud();

TreeMetricsExtractor::CloudPtr LoadPointCloud(const std::string& input_path);

std::string FormatMetricsSummary(const std::string& source,
                                 const TreeMetrics& metrics);

}  // namespace forestry

#endif  // TREE_METRICS_SUPPORT_H_
