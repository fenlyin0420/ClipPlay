#pragma once
#include <QDialog>
#include "ffmpeg/SegmentExporter.h"

class QLineEdit;
class QComboBox;
class QCheckBox;
class QLabel;

// 导出参数对话框：输出目录、容器格式、命名模板、是否合并。
class ExportDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ExportDialog(QWidget *parent = nullptr);

    SegmentExporter::Options options() const;
    void setDefaults(const QString &inputPath, const QString &lastOutDir);

private slots:
    void browseDir();

private:
    QLineEdit *m_outDirEdit = nullptr;
    QComboBox *m_containerBox = nullptr;
    QCheckBox *m_mergeCheck = nullptr;
    QLineEdit *m_patternEdit = nullptr;
    QLabel *m_infoLabel = nullptr;
    QString m_inputPath;
};
