#include "TreeMetricsExtractor.h"
#include "TreeMetricsSupport.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPaintEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>

namespace {

QString FormatDistance(double value) {
  return QString("%1 m").arg(value, 0, 'f', 3);
}

QString FormatArea(double value) {
  return QString("%1 m^2").arg(value, 0, 'f', 3);
}

QString FormatCount(std::size_t value) {
  return QString::number(static_cast<qulonglong>(value));
}

QColor PreviewBackgroundColor() {
  return QColor(11, 18, 32);
}

class PointCloudPreviewWidget final : public QWidget {
 public:
  explicit PointCloudPreviewWidget(QWidget* parent = nullptr)
      : QWidget(parent) {
    setMinimumSize(340, 280);
  }

  void Clear(const QString& message) {
    points_.clear();
    sourceLabel_.clear();
    totalPointCount_ = 0;
    sampledPointCount_ = 0;
    minX_ = minY_ = minZ_ = 0.0;
    maxX_ = maxY_ = maxZ_ = 0.0;
    emptyMessage_ = message;
    update();
  }

  void SetCloud(const forestry::TreeMetricsExtractor::CloudConstPtr& cloud,
                const QString& sourceLabel) {
    constexpr std::size_t kMaxPreviewPoints = 8000;

    if (!cloud || cloud->empty()) {
      Clear(QStringLiteral("Preview unavailable: point cloud is empty."));
      return;
    }

    points_.clear();
    points_.reserve(std::min<std::size_t>(cloud->size(), kMaxPreviewPoints));

    minX_ = minY_ = minZ_ = std::numeric_limits<double>::max();
    maxX_ = maxY_ = maxZ_ = std::numeric_limits<double>::lowest();

    const std::size_t stride =
        std::max<std::size_t>(1, (cloud->size() + kMaxPreviewPoints - 1) / kMaxPreviewPoints);

    for (std::size_t index = 0; index < cloud->size(); index += stride) {
      const auto& point = cloud->points[index];
      if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) {
        continue;
      }

      const double x = static_cast<double>(point.x);
      const double y = static_cast<double>(point.y);
      const double z = static_cast<double>(point.z);

      minX_ = std::min(minX_, x);
      minY_ = std::min(minY_, y);
      minZ_ = std::min(minZ_, z);
      maxX_ = std::max(maxX_, x);
      maxY_ = std::max(maxY_, y);
      maxZ_ = std::max(maxZ_, z);
      points_.push_back(PreviewPoint{x, y, z});
    }

    if (points_.empty()) {
      Clear(QStringLiteral("Preview unavailable: no finite points after sampling."));
      return;
    }

    sourceLabel_ = sourceLabel;
    totalPointCount_ = cloud->size();
    sampledPointCount_ = points_.size();
    emptyMessage_.clear();
    update();
  }

  bool HasPreviewData() const noexcept {
    return !points_.empty();
  }

 protected:
  void paintEvent(QPaintEvent* event) override {
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), PreviewBackgroundColor());

    const QRectF frame = rect().adjusted(12.0, 12.0, -12.0, -12.0);
    painter.setPen(QPen(QColor(74, 96, 122), 1.0));
    painter.drawRoundedRect(frame, 8.0, 8.0);

    painter.setPen(QColor(226, 232, 240));
    painter.drawText(frame.adjusted(12.0, 10.0, -12.0, 0.0),
                     Qt::AlignLeft | Qt::TextSingleLine,
                     QStringLiteral("Point cloud preview (XY top view)"));

    if (points_.empty()) {
      painter.setPen(QColor(148, 163, 184));
      painter.drawText(frame.adjusted(16.0, 36.0, -16.0, -16.0),
                       Qt::AlignCenter | Qt::TextWordWrap, emptyMessage_);
      return;
    }

    const QRectF plotRect = frame.adjusted(16.0, 38.0, -16.0, -42.0);
    painter.setPen(QPen(QColor(71, 85, 105), 1.0));
    painter.drawRect(plotRect);

    const double rangeX = maxX_ - minX_;
    const double rangeY = maxY_ - minY_;
    const double paddingX = std::max(rangeX * 0.05, 0.05);
    const double paddingY = std::max(rangeY * 0.05, 0.05);
    const double viewMinX = minX_ - paddingX;
    const double viewMaxX = maxX_ + paddingX;
    const double viewMinY = minY_ - paddingY;
    const double viewMaxY = maxY_ + paddingY;
    const double viewWidth = std::max(viewMaxX - viewMinX, 1e-6);
    const double viewHeight = std::max(viewMaxY - viewMinY, 1e-6);
    const double scale = std::min(plotRect.width() / viewWidth, plotRect.height() / viewHeight);
    const double drawnWidth = viewWidth * scale;
    const double drawnHeight = viewHeight * scale;
    const double originX = plotRect.left() + (plotRect.width() - drawnWidth) * 0.5;
    const double originY = plotRect.top() + (plotRect.height() - drawnHeight) * 0.5;
    const double zRange = std::max(maxZ_ - minZ_, 1e-9);

    for (const PreviewPoint& point : points_) {
      const double normalizedZ = std::clamp((point.z - minZ_) / zRange, 0.0, 1.0);
      const QColor color = QColor::fromHsvF(0.62 - 0.55 * normalizedZ, 0.75, 0.95, 0.9);
      painter.setPen(color);
      painter.drawPoint(QPointF(originX + (point.x - viewMinX) * scale,
                                originY + drawnHeight - (point.y - viewMinY) * scale));
    }

    painter.setPen(QColor(148, 163, 184));
    painter.drawText(frame.adjusted(12.0, 0.0, -12.0, -14.0),
                     Qt::AlignLeft | Qt::AlignBottom,
                     QStringLiteral("Source: %1").arg(sourceLabel_));
    painter.drawText(frame.adjusted(12.0, 0.0, -12.0, -14.0),
                     Qt::AlignHCenter | Qt::AlignBottom,
                     QStringLiteral("Sampled %1 / %2 points")
                         .arg(FormatCount(sampledPointCount_))
                         .arg(FormatCount(totalPointCount_)));
    painter.drawText(frame.adjusted(12.0, 0.0, -12.0, -14.0),
                     Qt::AlignRight | Qt::AlignBottom,
                     QStringLiteral("Blue low Z -> red high Z"));
  }

 private:
  struct PreviewPoint {
    double x{0.0};
    double y{0.0};
    double z{0.0};
  };

  std::vector<PreviewPoint> points_;
  QString sourceLabel_;
  QString emptyMessage_{QStringLiteral("Run extraction to refresh the preview.")};
  std::size_t totalPointCount_{0};
  std::size_t sampledPointCount_{0};
  double minX_{0.0};
  double minY_{0.0};
  double minZ_{0.0};
  double maxX_{0.0};
  double maxY_{0.0};
  double maxZ_{0.0};
};

bool ImageContainsPreviewInk(const QImage& image) {
  const QColor background = PreviewBackgroundColor();
  for (int y = 0; y < image.height(); ++y) {
    for (int x = 0; x < image.width(); ++x) {
      if (image.pixelColor(x, y) != background) {
        return true;
      }
    }
  }
  return false;
}

class TreeMetricsWidget final : public QWidget {
 public:
  TreeMetricsWidget() {
    setWindowTitle(QStringLiteral("Tree Metrics Extractor"));
    resize(1080, 760);
    BuildUi();
    UpdateInputMode();
    ResetResults();
    AppendLog(QStringLiteral("Ready. Select a file or use the synthetic demo cloud."));
  }

 private:
  void BuildUi() {
    syntheticCheck_ = new QCheckBox(QStringLiteral("Use synthetic demo cloud"), this);
    syntheticCheck_->setChecked(true);

    filePathEdit_ = new QLineEdit(this);
    filePathEdit_->setPlaceholderText(QStringLiteral("Select a .pcd, .las, or .laz file"));

    browseButton_ = new QPushButton(QStringLiteral("Browse..."), this);
    runButton_ = new QPushButton(QStringLiteral("Extract Metrics"), this);

    voxelSizeSpin_ = new QDoubleSpinBox(this);
    voxelSizeSpin_->setDecimals(3);
    voxelSizeSpin_->setRange(0.001, 5.0);
    voxelSizeSpin_->setSingleStep(0.01);
    voxelSizeSpin_->setValue(0.08);
    voxelSizeSpin_->setSuffix(QStringLiteral(" m"));

    minPointsSpin_ = new QSpinBox(this);
    minPointsSpin_->setRange(3, 1000000);
    minPointsSpin_->setValue(32);

    useGroundCheck_ = new QCheckBox(QStringLiteral("Specify ground elevation"), this);

    groundZSpin_ = new QDoubleSpinBox(this);
    groundZSpin_->setDecimals(3);
    groundZSpin_->setRange(-10000.0, 10000.0);
    groundZSpin_->setSingleStep(0.1);
    groundZSpin_->setValue(0.0);
    groundZSpin_->setSuffix(QStringLiteral(" m"));
    groundZSpin_->setEnabled(false);

    auto* inputLayout = new QFormLayout;
    auto* fileLayout = new QHBoxLayout;
    fileLayout->addWidget(filePathEdit_, 1);
    fileLayout->addWidget(browseButton_);

    inputLayout->addRow(QStringLiteral("Input mode"), syntheticCheck_);
    inputLayout->addRow(QStringLiteral("Point cloud file"), fileLayout);
    inputLayout->addRow(QStringLiteral("Voxel leaf size"), voxelSizeSpin_);
    inputLayout->addRow(QStringLiteral("Min points after filter"), minPointsSpin_);
    inputLayout->addRow(QStringLiteral("Ground elevation"), useGroundCheck_);
    inputLayout->addRow(QStringLiteral("Ground Z value"), groundZSpin_);
    inputLayout->addRow(QString(), runButton_);

    auto* inputGroup = new QGroupBox(QStringLiteral("Input and parameters"), this);
    inputGroup->setLayout(inputLayout);

    sourceValue_ = new QLabel(this);
    statusValue_ = new QLabel(this);
    heightValue_ = new QLabel(this);
    crownWidthValue_ = new QLabel(this);
    crownAreaValue_ = new QLabel(this);
    groundValue_ = new QLabel(this);
    zRangeValue_ = new QLabel(this);
    originalPointsValue_ = new QLabel(this);
    filteredPointsValue_ = new QLabel(this);
    messageValue_ = new QLabel(this);
    messageValue_->setWordWrap(true);

    auto* resultLayout = new QGridLayout;
    int row = 0;
    resultLayout->addWidget(new QLabel(QStringLiteral("Source"), this), row, 0);
    resultLayout->addWidget(sourceValue_, row++, 1);
    resultLayout->addWidget(new QLabel(QStringLiteral("Status"), this), row, 0);
    resultLayout->addWidget(statusValue_, row++, 1);
    resultLayout->addWidget(new QLabel(QStringLiteral("Tree height"), this), row, 0);
    resultLayout->addWidget(heightValue_, row++, 1);
    resultLayout->addWidget(new QLabel(QStringLiteral("Crown width"), this), row, 0);
    resultLayout->addWidget(crownWidthValue_, row++, 1);
    resultLayout->addWidget(new QLabel(QStringLiteral("Crown area"), this), row, 0);
    resultLayout->addWidget(crownAreaValue_, row++, 1);
    resultLayout->addWidget(new QLabel(QStringLiteral("Ground elevation"), this), row, 0);
    resultLayout->addWidget(groundValue_, row++, 1);
    resultLayout->addWidget(new QLabel(QStringLiteral("Z range"), this), row, 0);
    resultLayout->addWidget(zRangeValue_, row++, 1);
    resultLayout->addWidget(new QLabel(QStringLiteral("Original points"), this), row, 0);
    resultLayout->addWidget(originalPointsValue_, row++, 1);
    resultLayout->addWidget(new QLabel(QStringLiteral("Filtered points"), this), row, 0);
    resultLayout->addWidget(filteredPointsValue_, row++, 1);
    resultLayout->addWidget(new QLabel(QStringLiteral("Message"), this), row, 0);
    resultLayout->addWidget(messageValue_, row, 1);
    resultLayout->setColumnStretch(1, 1);

    auto* resultGroup = new QGroupBox(QStringLiteral("Extraction result"), this);
    resultGroup->setLayout(resultLayout);

    previewWidget_ = new PointCloudPreviewWidget(this);

    auto* previewGroup = new QGroupBox(QStringLiteral("Preview"), this);
    auto* previewLayout = new QVBoxLayout;
    previewLayout->addWidget(previewWidget_);
    previewGroup->setLayout(previewLayout);

    logView_ = new QPlainTextEdit(this);
    logView_->setReadOnly(true);
    logView_->setPlaceholderText(QStringLiteral("Extraction logs will appear here."));

    auto* logGroup = new QGroupBox(QStringLiteral("Log"), this);
    auto* logLayout = new QVBoxLayout;
    logLayout->addWidget(logView_);
    logGroup->setLayout(logLayout);

    auto* rootLayout = new QVBoxLayout;
    rootLayout->addWidget(inputGroup);
    auto* middleLayout = new QHBoxLayout;
    middleLayout->addWidget(resultGroup, 1);
    middleLayout->addWidget(previewGroup, 1);
    rootLayout->addLayout(middleLayout, 1);
    rootLayout->addWidget(logGroup, 1);
    setLayout(rootLayout);

    connect(syntheticCheck_, &QCheckBox::toggled, this, [this](bool) {
      UpdateInputMode();
    });
    connect(useGroundCheck_, &QCheckBox::toggled, this, [this](bool checked) {
      groundZSpin_->setEnabled(checked);
    });
    connect(browseButton_, &QPushButton::clicked, this, [this]() {
      BrowseForFile();
    });
    connect(runButton_, &QPushButton::clicked, this, [this]() {
      RunExtraction();
    });
  }

  void UpdateInputMode() {
    const bool useSynthetic = syntheticCheck_->isChecked();
    filePathEdit_->setEnabled(!useSynthetic);
    browseButton_->setEnabled(!useSynthetic);
  }

  void BrowseForFile() {
    const QString selectedPath = QFileDialog::getOpenFileName(
        this, QStringLiteral("Select tree point cloud"), filePathEdit_->text(),
        QStringLiteral("Point clouds (*.pcd *.las *.laz);;All files (*)"));
    if (!selectedPath.isEmpty()) {
      filePathEdit_->setText(selectedPath);
      syntheticCheck_->setChecked(false);
    }
  }

  forestry::TreeMetricsExtractorOptions CurrentOptions() const {
    forestry::TreeMetricsExtractorOptions options;
    options.voxel_leaf_size = static_cast<float>(voxelSizeSpin_->value());
    options.min_points_after_filter =
        static_cast<std::size_t>(minPointsSpin_->value());
    return options;
  }

  void ResetResults() {
    const QString placeholder = QStringLiteral("--");
    sourceValue_->setText(placeholder);
    statusValue_->setText(placeholder);
    heightValue_->setText(placeholder);
    crownWidthValue_->setText(placeholder);
    crownAreaValue_->setText(placeholder);
    groundValue_->setText(placeholder);
    zRangeValue_->setText(placeholder);
    originalPointsValue_->setText(placeholder);
    filteredPointsValue_->setText(placeholder);
    messageValue_->setText(placeholder);
  }

  void ApplyMetrics(const QString& source, const forestry::TreeMetrics& metrics) {
    sourceValue_->setText(source);
    statusValue_->setText(metrics.valid ? QStringLiteral("success")
                                        : QStringLiteral("failed"));
    heightValue_->setText(metrics.valid ? FormatDistance(metrics.height)
                                        : QStringLiteral("--"));
    crownWidthValue_->setText(metrics.valid ? FormatDistance(metrics.crown_width)
                                            : QStringLiteral("--"));
    crownAreaValue_->setText(metrics.valid ? FormatArea(metrics.crown_area)
                                           : QStringLiteral("--"));
    groundValue_->setText(FormatDistance(metrics.ground_z));
    zRangeValue_->setText(QString("[%1, %2] m")
                              .arg(metrics.min_z, 0, 'f', 3)
                              .arg(metrics.max_z, 0, 'f', 3));
    originalPointsValue_->setText(FormatCount(metrics.original_point_count));
    filteredPointsValue_->setText(FormatCount(metrics.filtered_point_count));
    messageValue_->setText(QString::fromStdString(metrics.message));
  }

  void AppendLog(const QString& message) {
    logView_->appendPlainText(message);
  }

  void RunExtraction() {
    try {
      forestry::TreeMetricsExtractor::CloudPtr cloud;
      QString source;

      if (syntheticCheck_->isChecked()) {
        source = QStringLiteral("synthetic-demo");
        cloud = forestry::CreateSyntheticTreeCloud();
      } else {
        if (filePathEdit_->text().trimmed().isEmpty()) {
          throw std::invalid_argument("please select a point cloud file");
        }
        source = filePathEdit_->text().trimmed();
        cloud = forestry::LoadPointCloud(source.toStdString());
      }

      previewWidget_->SetCloud(cloud, source);

      std::optional<double> groundZ;
      if (useGroundCheck_->isChecked()) {
        groundZ = groundZSpin_->value();
      }

      const forestry::TreeMetricsExtractor extractor(CurrentOptions());
      const forestry::TreeMetrics metrics =
          extractor.extract(cloud, groundZ);

      ApplyMetrics(source, metrics);

      if (metrics.valid) {
        AppendLog(QString::fromStdString(
            forestry::FormatMetricsSummary(source.toStdString(), metrics)));
      } else {
        AppendLog(QStringLiteral("Metric extraction failed: %1")
                      .arg(QString::fromStdString(metrics.message)));
      }
    } catch (const std::exception& error) {
      ResetResults();
      previewWidget_->Clear(QStringLiteral("Preview unavailable because loading or extraction failed."));
      statusValue_->setText(QStringLiteral("error"));
      messageValue_->setText(QString::fromUtf8(error.what()));
      AppendLog(QStringLiteral("Runtime error: %1")
                    .arg(QString::fromUtf8(error.what())));
    }
  }

  QCheckBox* syntheticCheck_{nullptr};
  QLineEdit* filePathEdit_{nullptr};
  QPushButton* browseButton_{nullptr};
  QPushButton* runButton_{nullptr};
  QDoubleSpinBox* voxelSizeSpin_{nullptr};
  QSpinBox* minPointsSpin_{nullptr};
  QCheckBox* useGroundCheck_{nullptr};
  QDoubleSpinBox* groundZSpin_{nullptr};
  QLabel* sourceValue_{nullptr};
  QLabel* statusValue_{nullptr};
  QLabel* heightValue_{nullptr};
  QLabel* crownWidthValue_{nullptr};
  QLabel* crownAreaValue_{nullptr};
  QLabel* groundValue_{nullptr};
  QLabel* zRangeValue_{nullptr};
  QLabel* originalPointsValue_{nullptr};
  QLabel* filteredPointsValue_{nullptr};
  QLabel* messageValue_{nullptr};
  PointCloudPreviewWidget* previewWidget_{nullptr};
  QPlainTextEdit* logView_{nullptr};
};

int RunHeadlessSmokeTest(int argc, char** argv) {
  QApplication app(argc, argv);

  forestry::TreeMetricsExtractorOptions options;
  options.voxel_leaf_size = 0.08F;
  options.min_points_after_filter = 32U;

  const forestry::TreeMetricsExtractor extractor(options);
  const auto cloud = forestry::CreateSyntheticTreeCloud();
  const forestry::TreeMetrics metrics = extractor.extract(cloud, 0.0);

  if (!metrics.valid) {
    std::cerr << "GUI smoke test failed: " << metrics.message << '\n';
    return 1;
  }

  PointCloudPreviewWidget preview;
  preview.resize(520, 360);
  preview.SetCloud(cloud, QStringLiteral("synthetic-demo"));
  preview.show();
  app.processEvents();

  if (!preview.HasPreviewData()) {
    std::cerr << "GUI smoke test failed: preview has no sampled points\n";
    return 1;
  }

  QImage image(preview.size(), QImage::Format_ARGB32_Premultiplied);
  image.fill(PreviewBackgroundColor());
  preview.render(&image);
  if (!ImageContainsPreviewInk(image)) {
    std::cerr << "GUI smoke test failed: preview did not render\n";
    return 1;
  }

  std::cout << forestry::FormatMetricsSummary("synthetic-demo", metrics);
  std::cout << "Preview rendering   : ok\n";
  std::cout << "Preview sampled pts : " << cloud->size() << '\n';
  return 0;
}

void PrintUsage(const char* executableName) {
  std::cout << "Usage: " << executableName << " [--headless-smoke-test]\n";
  std::cout << "  no arguments            : launch the Qt desktop interface\n";
  std::cout << "  --headless-smoke-test   : run a non-interactive synthetic demo and preview check\n";
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) {
    const std::string argument = argv[1];
    if (argument == "--headless-smoke-test") {
      return RunHeadlessSmokeTest(argc, argv);
    }
    if (argument == "--help" || argument == "-h") {
      PrintUsage(argv[0]);
      return 0;
    }
  }

  QApplication app(argc, argv);
  TreeMetricsWidget widget;
  widget.show();
  return app.exec();
}
