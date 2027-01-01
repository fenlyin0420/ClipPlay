#include "ExportDialog.h"

#include <QLineEdit>
#include <QComboBox>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QFileInfo>
#include <QDialogButtonBox>

ExportDialog::ExportDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("导出片段"));
    setMinimumWidth(460);

    m_outDirEdit = new QLineEdit(this);
    m_outDirEdit->setPlaceholderText(tr("选择输出目录…"));
    QPushButton *browseBtn = new QPushButton(tr("浏览…"), this);
    connect(browseBtn, &QPushButton::clicked, this, &ExportDialog::browseDir);

    QHBoxLayout *dirRow = new QHBoxLayout;
    dirRow->addWidget(m_outDirEdit);
    dirRow->addWidget(browseBtn);

    m_containerBox = new QComboBox(this);
    m_containerBox->addItem(tr("与源文件相同"), "same");
    m_containerBox->addItem("MP4 (.mp4)", "mp4");
    m_containerBox->addItem("MKV (.mkv)", "mkv");
    m_containerBox->addItem("TS (.ts)", "ts");

    m_mergeCheck = new QCheckBox(tr("同时输出一个合并文件"), this);
    m_mergeCheck->setToolTip(tr("要求片段使用相同的编码"));
    m_patternEdit = new QLineEdit(this);
    m_patternEdit->setText("{name}_part{index}");
    m_patternEdit->setToolTip(tr("可用变量 {name}、{index}、{start}、{end}"));
    m_infoLabel = new QLabel(this);
    m_infoLabel->setWordWrap(true);
    m_infoLabel->setProperty("muted", true);
    m_infoLabel->setTextFormat(Qt::PlainText);

    QFormLayout *form = new QFormLayout;
    form->setVerticalSpacing(7);
    form->addRow(tr("输出目录"), dirRow);
    form->addRow(tr("容器格式"), m_containerBox);
    form->addRow(tr("命名模板"), m_patternEdit);

    QPushButton *okBtn = new QPushButton(tr("开始导出"), this);
    okBtn->setProperty("primary", true);
    okBtn->setDefault(true);
    connect(okBtn, &QPushButton::clicked, this, &QDialog::accept);
    QPushButton *cancelBtn = new QPushButton(tr("取消"), this);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    auto *buttons = new QDialogButtonBox(this);
    buttons->addButton(cancelBtn, QDialogButtonBox::RejectRole);
    buttons->addButton(okBtn, QDialogButtonBox::AcceptRole);
    connect(m_outDirEdit, &QLineEdit::textChanged, this, [okBtn](const QString &text) {
        okBtn->setEnabled(!text.trimmed().isEmpty());
    });

    QVBoxLayout *main = new QVBoxLayout(this);
    main->setContentsMargins(14, 12, 14, 10);
    main->setSpacing(8);
    main->addWidget(m_infoLabel);
    main->addLayout(form);
    main->addWidget(m_mergeCheck);
    main->addStretch();
    main->addWidget(buttons);
}

void ExportDialog::setDefaults(const QString &inputPath, const QString &lastOutDir)
{
    m_inputPath = inputPath;
    const QFileInfo in(inputPath);
    m_infoLabel->setText(tr("%1\n流复制保留原始画质，片段起点对齐源视频关键帧。")
                             .arg(in.fileName()));
    if (!lastOutDir.isEmpty())
        m_outDirEdit->setText(lastOutDir);
    else
        m_outDirEdit->setText(QFileInfo(inputPath).absolutePath());
}

void ExportDialog::browseDir()
{
    const QString dir = QFileDialog::getExistingDirectory(
        this, tr("选择输出目录"), m_outDirEdit->text(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontUseNativeDialog);
    if (!dir.isEmpty())
        m_outDirEdit->setText(dir);
}

SegmentExporter::Options ExportDialog::options() const
{
    SegmentExporter::Options opts;
    opts.inputPath = m_inputPath;
    opts.outDir = m_outDirEdit->text().trimmed();
    opts.container = m_containerBox->currentData().toString();
    opts.merge = m_mergeCheck->isChecked();
    opts.namePattern = m_patternEdit->text().isEmpty()
                             ? QStringLiteral("{name}_part{index}")
                             : m_patternEdit->text();
    return opts;
}
