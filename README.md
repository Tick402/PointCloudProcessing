# TreeMetricsExtractor


## pixi 环境

```bash
./pixi-local.sh install
```

## 构建

### Debug

```bash
./pixi-local.sh run configure-debug
./pixi-local.sh run build-debug
```

### Release

```bash
./pixi-local.sh run configure
./pixi-local.sh run build
```

### 原生命令

```bash
cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug
```

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## 命令行运行

### 内置示例

```bash
./pixi-local.sh run run
./pixi-local.sh run run-debug
```

### 真实点云文件

```bash
./pixi-local.sh run run-debug /path/to/tree.pcd
./pixi-local.sh run run-debug /path/to/tree.las
./pixi-local.sh run run-debug /path/to/tree.laz 412.35
```

### 帮助

```bash
./build-debug/tree_metrics_demo --help
```

## GUI

### 启动

```bash
./pixi-local.sh run run-gui
./pixi-local.sh run run-gui-debug
```

### 无界面验证

```bash
./pixi-local.sh run gui-smoke-test
```

### 帮助

```bash
./build-debug/tree_metrics_gui --help
```

## 调试

```bash
./pixi-local.sh run debug
./pixi-local.sh run debug-gui
```

## 关闭 GUI 构建

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DTREE_METRICS_BUILD_GUI=OFF
cmake --build build
```
