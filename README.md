# TreeMetricsExtractor

一个基于 **C++17 + PCL 1.12+ + Eigen3** 的单木点云参数提取示例。核心类 `forestry::TreeMetricsExtractor` 接收已经完成单木分割的 `pcl::PointCloud<pcl::PointXYZ>`，输出树高、冠幅和冠层投影面积，适合直接集成到上游分割或清洗流程之后。

## 当前代码实现了什么

### 输入

- `pcl::PointCloud<pcl::PointXYZ>::Ptr` 或 `ConstPtr`
- 点云单位默认按 **米** 处理
- 可选传入 `ground_z` 作为地面高程；不传时使用点云最小 `Z`

### 输出

`TreeMetricsExtractor::extract()` 返回 `TreeMetrics`：

| 字段 | 含义 |
| --- | --- |
| `height` | 树高，按 `max_z - ground_z` 计算 |
| `crown_width` | 冠幅，按 XY 平面凸包顶点之间的最大距离计算 |
| `crown_area` | 冠层投影面积，按 XY 平面凸包面积计算 |
| `min_z` / `max_z` | 预处理后点云的高程范围 |
| `ground_z` | 实际参与计算的地面高程 |
| `original_point_count` | 输入点数 |
| `filtered_point_count` | 预处理后点数 |
| `valid` | 指标是否计算成功 |
| `message` | 状态或失败原因 |

### 预处理

当前实现的预处理逻辑在 `TreeMetricsExtractor::preprocess()` 中：

1. 移除 NaN 点：`pcl::removeNaNFromPointCloud`
2. 体素下采样：`pcl::VoxelGrid`

对应配置结构体：

```cpp
struct TreeMetricsExtractorOptions {
  float voxel_leaf_size{0.05F};
  std::size_t min_points_after_filter{16};
};
```

### 指标计算方法

1. 计算预处理后点云的 `min_z` 与 `max_z`
2. 用 `ground_z` 计算树高
3. 将点云投影到 XY 平面
4. 构建二维凸包 `pcl::ConvexHull`
5. 用凸包多边形面积作为 `crown_area`
6. 用凸包点集最大两点距离作为 `crown_width`

## 项目文件说明

| 文件 | 说明 |
| --- | --- |
| `TreeMetricsExtractor.h` | 对外接口、配置项和结果结构体定义 |
| `TreeMetricsExtractor.cpp` | 预处理与指标提取实现 |
| `main.cpp` | 命令行示例程序，支持模拟点云与真实点云文件 |
| `CMakeLists.txt` | CMake 构建脚本 |
| `pixi.toml` | pixi 环境和常用任务 |
| `.gitignore` | 构建产物忽略规则 |

## 依赖

### 方案一：使用 pixi（推荐）

仓库已经提供 `pixi.toml`，会安装：

- `cmake`
- `ninja`
- `pkg-config`
- `eigen`
- `pcl`
- `libpdal`

安装环境：

```bash
pixi install
```

### 方案二：直接使用系统环境

至少需要：

- CMake 3.16+
- 支持 C++17 的编译器
- Eigen3
- PCL 1.12+（`common`、`filters`、`surface`、`io` 组件）

`main.cpp` 中对 `LAS/LAZ` 的支持依赖 **PDAL**。如果 CMake 没有找到 `PDAL`，程序仍可构建，但示例程序只能读取 `PCD` 文件；读取 `LAS/LAZ` 时会直接报错。

## 构建

### 使用 pixi

Release：

```bash
pixi run configure
pixi run build
```

Debug：

```bash
pixi run configure-debug
pixi run build-debug
```

### 使用原生命令

Release：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Debug：

```bash
cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug
```

## 运行

### 1. 运行内置模拟单木示例

不带参数时，`main.cpp` 会自动生成一棵模拟树的点云：

```bash
pixi run run
```

或：

```bash
./build/tree_metrics_demo
```

### 2. 读取真实点云文件

程序用法：

```bash
tree_metrics_demo [tree.pcd|tree.las|tree.laz] [ground_z]
```

示例：

```bash
pixi run run-debug /path/to/tree.pcd
pixi run run-debug /path/to/tree.las
pixi run run-debug /path/to/tree.laz 412.35
```

- 第一个参数：点云文件路径
- 第二个参数：可选地面高程
- 未传 `ground_z` 时，默认使用点云最小 `Z`

帮助信息：

```bash
pixi run run-debug --help
```

### 3. 输出示例

```text
Tree metrics extracted successfully
Source          : synthetic-demo
Original points : 5600
Filtered points : 3000
Ground elevation: 0.000 m
Tree height     : 13.200 m
Crown width     : 4.700 m
Crown area      : 15.800 m^2
Z range         : [-0.010, 13.190] m
```

数值会随输入点云和体素大小变化而变化。

## 如何在代码中集成

```cpp
#include "TreeMetricsExtractor.h"

forestry::TreeMetricsExtractorOptions options;
options.voxel_leaf_size = 0.08F;
options.min_points_after_filter = 32U;

forestry::TreeMetricsExtractor extractor(options);

auto cloud = forestry::TreeMetricsExtractor::CloudPtr(
    new forestry::TreeMetricsExtractor::CloudT);

// 向 cloud 填充单木点云...

const forestry::TreeMetrics metrics = extractor.extract(cloud, 0.0);
if (metrics.valid) {
  // 使用 metrics.height / metrics.crown_width / metrics.crown_area
}
```

如果你的系统已经在内存中持有单木点云，直接调用 `extract()` 即可。命令行文件读取、参数解析和输出格式可以参考 `main.cpp`。

## 调试说明

### 1. 构建 Debug 版本

```bash
pixi run configure-debug
pixi run build-debug
```

### 2. 先直接跑一遍 Debug 程序

```bash
pixi run run-debug
```

调试真实数据时：

```bash
pixi run run-debug /path/to/tree.pcd
pixi run run-debug /path/to/tree.las 412.35
```

这一步适合先确认输入文件、参数和报错信息是否正确。

### 3. 使用 GDB 单步调试

```bash
pixi run debug
```

进入 GDB 后，建议优先关注这些函数：

- `forestry::TreeMetricsExtractor::extract`
- `forestry::TreeMetricsExtractor::preprocess`
- `forestry::TreeMetricsExtractor::computeDiameter`
- `forestry::TreeMetricsExtractor::computePolygonArea`
- `LoadPointCloud`

常用调试命令：

```gdb
break forestry::TreeMetricsExtractor::extract
run
next
print input_cloud->size()
print metrics
```

如果你要调试真实文件输入，可以直接在 GDB 中带参数运行：

```gdb
run /path/to/tree.pcd
run /path/to/tree.laz 412.35
```

### 4. 常见问题排查

| 现象 | 可能原因 |
| --- | --- |
| `input cloud is null` | 调用方传入了空指针 |
| `input cloud is empty` | 文件加载成功但点云没有点 |
| `not enough points after preprocessing` | 体素过大，或原始点数过少 |
| `computed height is non-positive` | 传入的 `ground_z` 高于树顶，或点云高程异常 |
| `invalid crown area` / `invalid crown width` | 投影后的有效点不足，或冠层几何退化 |
| `LAS/LAZ support is not enabled in this build` | 当前构建没有检测到 PDAL |

## 后续可扩展方向

- 增加离群点剔除，如 `StatisticalOutlierRemoval`
- 支持更多冠幅定义方式，如平均冠幅、南北/东西方向冠幅
- 增加胸径（DBH）和冠长等林业指标
