# TreeMetricsExtractor

一个基于 **C++17 + PCL 1.12+ + Eigen3** 的单木点云林业参数提取示例。项目提供模块化类 `TreeMetricsExtractor`，可从单木分割后的点云中提取基础林业指标，适合作为大型工程中的轻量级组件。

## 功能概览

- 输入：`pcl::PointCloud<pcl::PointXYZ>::Ptr` / `ConstPtr`
- 示例程序支持直接读取真实 `PCD` / `LAS` / `LAZ` 文件
- 预处理：NaN 清理 + `pcl::VoxelGrid` 体素下采样
- 输出指标：
  - `height`：树高，默认 `max_z - min_z`，也支持显式传入地面高程
  - `crown_width`：冠幅，采用 XY 投影凸包上的最大点对距离
  - `crown_area`：冠层投影面积，采用 XY 投影凸包面积
  - `valid`：提取是否成功
- 补充字段：
  - `min_z` / `max_z`
  - `ground_z`
  - `original_point_count` / `filtered_point_count`
  - `message`：失败原因或状态信息

## 文件说明

| 文件 | 说明 |
| --- | --- |
| `TreeMetricsExtractor.h` | 对外接口、配置结构体和输出结构体 |
| `TreeMetricsExtractor.cpp` | 点云预处理与指标计算实现 |
| `main.cpp` | 生成单木模拟点云并调用提取器的测试程序 |
| `CMakeLists.txt` | CMake 构建脚本 |
| `.gitignore` | 常见构建产物忽略规则 |
| `pixi.toml` | 本地依赖环境与常用任务定义 |

## 计算流程

1. 校验输入点云是否为空。
2. 清理 NaN 点。
3. 使用 `VoxelGrid` 进行去噪与下采样。
4. 计算滤波后点云 Z 方向范围。
5. 将点云投影到 XY 平面，并构建二维凸包。
6. 通过凸包计算冠层投影面积和最大投影直径。

## 使用 pixi 构建环境

当前仓库已经适配 `pixi`，适合在服务器用户目录下创建本地依赖环境，不需要系统级安装。

首次安装依赖：

```bash
pixi install
```

## 构建

确保系统已安装：

- CMake 3.16+
- 支持 C++17 的编译器
- Eigen3
- PCL 1.12+（至少包含 `common`、`filters`、`surface` 组件）

推荐直接使用 pixi 任务：

```bash
pixi run configure
pixi run build
```

等价的底层命令为：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

## 运行

```bash
pixi run run
```

读取真实点云：

```bash
pixi run run-debug /path/to/tree.pcd
pixi run run-debug /path/to/tree.las 412.35
```

第二个参数可选，表示地面高程；如果不传，则默认使用点云最小 Z。

示例输出类似：

```text
Tree metrics extracted successfully
Original points : 5600
Filtered points : 3000
Ground elevation: 0.000 m
Tree height     : 13.200 m
Crown width     : 4.700 m
Crown area      : 15.800 m^2
Z range         : [-0.010, 13.190] m
```

具体数值会随体素参数和模拟点云分布略有变化。

## 调试方法

### 1. 生成 Debug 版本

```bash
pixi run configure-debug
pixi run build-debug
```

### 2. 直接运行

```bash
pixi run run-debug
```

若要调试真实数据：

```bash
pixi run run-debug /path/to/tree.pcd
```

### 3. 使用 GDB 调试

```bash
pixi run debug
```

进入 GDB 后，可重点关注以下位置：

- `forestry::TreeMetricsExtractor::extract`
- `forestry::TreeMetricsExtractor::preprocess`
- `forestry::TreeMetricsExtractor::computeDiameter`
- `forestry::TreeMetricsExtractor::computePolygonArea`

常用调试命令：

```gdb
break forestry::TreeMetricsExtractor::extract
run
next
print metrics
```

## 集成示例

```cpp
#include "TreeMetricsExtractor.h"

forestry::TreeMetricsExtractor extractor;
auto cloud = forestry::TreeMetricsExtractor::CloudPtr(
    new forestry::TreeMetricsExtractor::CloudT);

// 向 cloud 填充单木点云...

const auto metrics = extractor.extract(cloud, 0.0);
if (metrics.valid) {
  // 使用 metrics.height / metrics.crown_width / metrics.crown_area
}
```

如果你的上游流程已经把单木点云读入内存，则直接调用 `extract` 即可；如果需要从磁盘加载真实 `PCD/LAS` 文件，可参考 `main.cpp` 中的文件读取逻辑。

## 可扩展方向

- 增加 DBH（胸径）估计
- 支持 LAS/PCD/PLY 输入输出
- 增加离群点剔除（如 StatisticalOutlierRemoval）
- 支持更多冠幅定义方式（平均宽度、分方向宽度）
