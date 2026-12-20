// SPDX-License-Identifier: GPL-3.0-only
#include "MainWindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPixmap>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QStandardItemModel>
#include <QUrl>
#include <QVBoxLayout>

#include "Containers.h"
#include "EncoderProbe.h"
#include "ProcessUtil.h"
#include "Theme.h"
#include "version.h"

namespace {

const char* const VideoFilter =
    "動画ファイル (*.mp4 *.mov *.m4v *.mkv *.avi *.mts *.m2ts *.ts *.wmv *.webm);;すべてのファイル (*.*)";

constexpr int AutoEncoder = -1;

QString formatSize(qint64 bytes)
{
    if (bytes >= 1024LL * 1024 * 1024)
        return QStringLiteral("%1 GB").arg(bytes / (1024.0 * 1024 * 1024), 0, 'f', 2);
    return QStringLiteral("%1 MB").arg(bytes / (1024.0 * 1024), 0, 'f', 1);
}

QString formatRemaining(qint64 seconds)
{
    if (seconds >= 3600)
        return QObject::tr("約 %1時間%2分").arg(seconds / 3600).arg((seconds % 3600) / 60);
    return QObject::tr("約 %1分%2秒").arg(seconds / 60).arg(seconds % 60);
}

void showInExplorer(const QString& file)
{
    QProcess::startDetached(QStringLiteral("explorer.exe"),
                            {QStringLiteral("/select,"), QDir::toNativeSeparators(file)});
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Slimdown %1").arg(QStringLiteral(SLIMDOWN_VERSION)));
    setAcceptDrops(true);

    m_compressor = new Compressor(this);
    connect(m_compressor, &Compressor::statusChanged, this, [this](const QString& text) { m_status->setText(text); });
    connect(m_compressor, &Compressor::progressChanged, this, &MainWindow::onProgress);
    connect(m_compressor, &Compressor::previewFrame, this, &MainWindow::onPreview);
    connect(m_compressor, &Compressor::finished, this, &MainWindow::onFinished);

    buildUi();
    buildMenu();

    QSettings settings;
    m_outputEdit->setText(settings.value(QStringLiteral("outputDir")).toString());
    m_qualityCombo->setCurrentIndex(qBound(0, settings.value(QStringLiteral("quality"), 1).toInt(), 2));

    setRunning(false);
    probeEncoders();
}

void MainWindow::buildUi()
{
    using Theme::makeLabel;
    using Theme::makePanel;

    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    // --- what to compress, and how
    auto* jobPanel = makePanel(central);
    auto* jobLayout = new QVBoxLayout(jobPanel);
    jobLayout->setContentsMargins(12, 10, 12, 12);
    jobLayout->setSpacing(8);
    auto* jobHeader = new QHBoxLayout;
    jobHeader->setSpacing(10);
    jobHeader->addWidget(makeLabel(tr("動画"), "deckTag", jobPanel));
    jobHeader->addWidget(makeLabel(tr("ここに動画をドラッグしても選べます"), "note", jobPanel));
    jobHeader->addStretch();
    jobLayout->addLayout(jobHeader);

    auto* form = new QGridLayout;
    form->setHorizontalSpacing(10);
    form->setVerticalSpacing(6);
    form->setColumnStretch(1, 1);
    const auto addField = [&](const QString& text, QWidget* field) {
        const int row = form->rowCount();
        auto* label = makeLabel(text, "muted", jobPanel);
        label->setBuddy(field);
        form->addWidget(label, row, 0);
        return row;
    };

    m_inputEdit = new QLineEdit(jobPanel);
    m_inputEdit->setReadOnly(true);
    m_inputEdit->setPlaceholderText(tr("圧縮する動画を選んでください"));
    m_inputButton = new QPushButton(tr("選択…"), jobPanel);
    connect(m_inputButton, &QPushButton::clicked, this, &MainWindow::chooseInput);
    int row = addField(tr("圧縮する動画"), m_inputEdit);
    form->addWidget(m_inputEdit, row, 1, 1, 2);
    form->addWidget(m_inputButton, row, 3);

    m_outputEdit = new QLineEdit(jobPanel);
    m_outputEdit->setReadOnly(true);
    m_outputEdit->setPlaceholderText(tr("（空欄なら元の動画と同じフォルダー）"));
    m_outputClearButton = new QPushButton(tr("空欄に戻す"), jobPanel);
    connect(m_outputClearButton, &QPushButton::clicked, this, [this] {
        m_outputEdit->clear();
        QSettings().remove(QStringLiteral("outputDir"));
    });
    m_outputButton = new QPushButton(tr("選択…"), jobPanel);
    connect(m_outputButton, &QPushButton::clicked, this, &MainWindow::chooseOutputDir);
    row = addField(tr("保存先フォルダー"), m_outputEdit);
    form->addWidget(m_outputEdit, row, 1);
    form->addWidget(m_outputClearButton, row, 2);
    form->addWidget(m_outputButton, row, 3);

    m_qualityCombo = new QComboBox(jobPanel);
    for (Quality q : {Quality::High, Quality::Standard, Quality::Small})
        m_qualityCombo->addItem(Encoders::qualityLabel(q), static_cast<int>(q));
    connect(m_qualityCombo, &QComboBox::currentIndexChanged, this,
            [](int index) { QSettings().setValue(QStringLiteral("quality"), index); });
    row = addField(tr("画質"), m_qualityCombo);
    form->addWidget(m_qualityCombo, row, 1, 1, 3);

    m_encoderCombo = new QComboBox(jobPanel);
    m_encoderCombo->addItem(tr("確認しています…"));
    row = addField(tr("圧縮に使うもの"), m_encoderCombo);
    form->addWidget(m_encoderCombo, row, 1, 1, 3);
    jobLayout->addLayout(form);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    m_startButton = new QPushButton(tr("圧縮開始"), jobPanel);
    m_startButton->setObjectName(QStringLiteral("startButton"));
    m_startButton->setProperty("kind", QStringLiteral("take"));
    m_startButton->setDefault(true);
    connect(m_startButton, &QPushButton::clicked, this, &MainWindow::startCompression);
    m_cancelButton = new QPushButton(tr("中止"), jobPanel);
    m_cancelButton->setObjectName(QStringLiteral("cancelButton"));
    m_cancelButton->setProperty("kind", QStringLiteral("stop"));
    connect(m_cancelButton, &QPushButton::clicked, m_compressor, &Compressor::cancel);
    buttons->addWidget(m_startButton, 3);
    buttons->addWidget(m_cancelButton, 1);
    jobLayout->addSpacing(2);
    jobLayout->addLayout(buttons);
    layout->addWidget(jobPanel);

    // --- progress
    auto* viewPanel = makePanel(central);
    auto* viewLayout = new QVBoxLayout(viewPanel);
    viewLayout->setContentsMargins(12, 10, 12, 12);
    viewLayout->setSpacing(8);
    auto* viewHeader = new QHBoxLayout;
    viewHeader->setSpacing(10);
    viewHeader->addWidget(makeLabel(tr("プレビュー"), "deckTag", viewPanel));
    viewHeader->addStretch();
    m_state = makeLabel(QString(), "state", viewPanel);
    m_state->setObjectName(QStringLiteral("state"));
    viewHeader->addWidget(m_state);
    viewLayout->addLayout(viewHeader);

    m_preview = makeLabel(QString(), "screen", viewPanel);
    m_preview->setMinimumSize(Compressor::PreviewWidth, Compressor::PreviewHeight);
    m_preview->setAlignment(Qt::AlignCenter);
    viewLayout->addWidget(m_preview, 1);

    m_progress = new QProgressBar(viewPanel);
    m_progress->setRange(0, 1000);
    m_progress->setTextVisible(false);
    viewLayout->addWidget(m_progress);

    m_status = makeLabel(QString(), "heading", viewPanel);
    m_status->setWordWrap(true);
    viewLayout->addWidget(m_status);
    m_detail = makeLabel(QString(), "muted", viewPanel);
    m_detail->setWordWrap(true);
    m_detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
    viewLayout->addWidget(m_detail);
    layout->addWidget(viewPanel, 1);

    setCentralWidget(central);
    setMinimumWidth(620);
}

void MainWindow::setState(const QString& text, const char* tone)
{
    m_state->setText(text);
    Theme::setStyleProperty(m_state, "tone", QString::fromLatin1(tone));
}

void MainWindow::buildMenu()
{
    QMenu* help = menuBar()->addMenu(tr("ヘルプ(&H)"));
    help->addAction(tr("ライセンス情報(&L)"), this, &MainWindow::openLicenses);
    help->addAction(tr("バージョン情報(&A)"), this, &MainWindow::showAbout);
}

void MainWindow::probeEncoders()
{
    m_ffmpeg = ProcessUtil::findFfmpeg();
    if (m_ffmpeg.isEmpty()) {
        m_encoderCombo->clear();
        m_encoderCombo->addItem(tr("ffmpeg が見つかりません"));
        setState(tr("エラー"), "live");
        m_status->setText(tr("ffmpeg.exe が見つかりません。"));
        m_detail->setText(tr("Slimdown.exe と同じフォルダーに ffmpeg.exe を置くか、インストールし直してください。"));
        return;
    }
    setState(tr("確認中"), "busy");
    m_status->setText(tr("この PC で使える GPU を確認しています…"));
    auto* probe = new EncoderProbe(m_ffmpeg, this);
    connect(probe, &EncoderProbe::finished, this, [this, probe](const QList<Encoder>& available) {
        probe->deleteLater();
        onProbeFinished(available);
    });
    probe->start();
}

void MainWindow::onProbeFinished(const QList<Encoder>& available)
{
    m_available = available;
    m_probed = true;
    m_encoderCombo->clear();

    if (available.isEmpty()) {
        m_encoderCombo->addItem(tr("使えるものがありません"));
        setState(tr("エラー"), "live");
        m_status->setText(tr("圧縮に使える方式が見つかりませんでした。"));
        m_detail->setText(tr("同梱の ffmpeg.exe が壊れている可能性があります。インストールし直してください。"));
        setRunning(false);
        return;
    }

    QStringList gpus;
    for (Encoder e : available)
        if (e != Encoder::Cpu)
            gpus << Encoders::label(e);
    const Encoder first = available.first();
    m_encoderCombo->addItem(tr("自動（%1）").arg(Encoders::label(first)), AutoEncoder);
    for (Encoder e : Encoders::all()) {
        const bool ok = available.contains(e);
        m_encoderCombo->addItem(ok ? Encoders::label(e) : tr("%1 ― この PC では使えません").arg(Encoders::label(e)),
                                static_cast<int>(e));
        if (!ok) {
            // Greyed out but visible, so it is clear what was checked.
            if (auto* model = qobject_cast<QStandardItemModel*>(m_encoderCombo->model()))
                model->item(m_encoderCombo->count() - 1)->setEnabled(false);
        }
    }

    const QString saved = QSettings().value(QStringLiteral("encoder")).toString();
    for (int i = 0; i < m_encoderCombo->count(); ++i) {
        const int value = m_encoderCombo->itemData(i).toInt();
        if (value != AutoEncoder && Encoders::ffmpegName(static_cast<Encoder>(value)) == saved
            && available.contains(static_cast<Encoder>(value)))
            m_encoderCombo->setCurrentIndex(i);
    }
    connect(m_encoderCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        const int value = m_encoderCombo->itemData(index).toInt();
        QSettings().setValue(QStringLiteral("encoder"),
                             value == AutoEncoder ? QString() : Encoders::ffmpegName(static_cast<Encoder>(value)));
    });

    setState(tr("待機中"));
    m_status->setText(tr("動画を選んで「圧縮開始」を押してください"));
    m_detail->setText(gpus.isEmpty() ? tr("GPU での圧縮は使えません。CPU で圧縮します（時間がかかります）。")
                                     : tr("使える GPU: %1").arg(gpus.join(QStringLiteral("、"))));
    setRunning(false);
}

void MainWindow::setInputFile(const QString& path)
{
    m_inputEdit->setText(QDir::toNativeSeparators(path));
    m_inputSize = QFileInfo(path).size();
}

void MainWindow::chooseInput()
{
    QString startDir = QSettings().value(QStringLiteral("inputDir")).toString();
    const QString path = QFileDialog::getOpenFileName(this, tr("圧縮する動画を選択"), startDir, tr(VideoFilter));
    if (path.isEmpty())
        return;
    QSettings().setValue(QStringLiteral("inputDir"), QFileInfo(path).absolutePath());
    setInputFile(path);
}

void MainWindow::chooseOutputDir()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("保存先フォルダーを選択"), m_outputEdit->text());
    if (dir.isEmpty())
        return;
    m_outputEdit->setText(QDir::toNativeSeparators(dir));
    QSettings().setValue(QStringLiteral("outputDir"), m_outputEdit->text());
}

QString MainWindow::outputPathFor(const QString& input) const
{
    const QFileInfo info(input);
    const QString dir = m_outputEdit->text().isEmpty() ? info.absolutePath() : m_outputEdit->text();
    const QString name = info.completeBaseName() + QStringLiteral("_compressed.")
        + Containers::outputSuffix(info.suffix());
    return QDir(dir).filePath(name);
}

void MainWindow::startCompression()
{
    const QString input = m_inputEdit->text();
    if (input.isEmpty()) {
        QMessageBox::warning(this, tr("Slimdown"), tr("圧縮する動画を選択してください。"));
        return;
    }
    if (!QFileInfo::exists(input)) {
        QMessageBox::warning(this, tr("Slimdown"), tr("動画が見つかりません。\n%1").arg(input));
        return;
    }
    if (!m_outputEdit->text().isEmpty() && !QFileInfo(m_outputEdit->text()).isDir()) {
        QMessageBox::warning(this, tr("Slimdown"), tr("保存先フォルダーが見つかりません。\n%1").arg(m_outputEdit->text()));
        return;
    }

    const QString output = outputPathFor(input);
    if (QFileInfo::exists(output)) {
        const auto answer = QMessageBox::question(
            this, tr("Slimdown"),
            tr("同じ名前のファイルがすでにあります。上書きしますか？\n\n%1").arg(QDir::toNativeSeparators(output)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
    }

    CompressJob job;
    job.ffmpeg = m_ffmpeg;
    job.input = input;
    job.output = output;
    job.quality = static_cast<Quality>(m_qualityCombo->currentData().toInt());
    const int choice = m_encoderCombo->currentData().toInt();
    if (choice == AutoEncoder) {
        job.encoders = m_available; // best first, the rest as fallbacks
    } else {
        job.encoders = {static_cast<Encoder>(choice)};
        if (static_cast<Encoder>(choice) != Encoder::Cpu && m_available.contains(Encoder::Cpu))
            job.encoders.append(Encoder::Cpu);
    }
    m_inputSize = QFileInfo(input).size();

    m_preview->setPixmap({});
    m_preview->setText(tr("プレビュー準備中…"));
    m_progress->setRange(0, 1000);
    m_progress->setValue(0);
    setState(tr("圧縮中"), "live");
    m_detail->setText(tr("準備中…"));
    setRunning(true);
    m_compressor->start(job);
}

void MainWindow::onProgress(double percent, qint64 remainingSec)
{
    if (percent < 0) {
        m_progress->setRange(0, 0); // length unknown: busy indicator
        m_detail->setText(tr("圧縮中（動画の長さが分からないため残り時間は出せません）"));
        return;
    }
    m_progress->setRange(0, 1000);
    m_progress->setValue(static_cast<int>(percent * 10));
    QString text = tr("進捗: %1%").arg(percent, 0, 'f', 1);
    if (remainingSec >= 0)
        text += tr("　|　残り時間: %1").arg(formatRemaining(remainingSec));
    m_detail->setText(text);
}

void MainWindow::onPreview(const QImage& image)
{
    m_preview->setPixmap(QPixmap::fromImage(image));
}

void MainWindow::onFinished(const CompressResult& result)
{
    setRunning(false);
    m_progress->setRange(0, 1000);
    if (m_closing)
        return;

    switch (result.outcome) {
    case CompressResult::Succeeded: {
        m_progress->setValue(1000);
        const qint64 outSize = QFileInfo(result.output).size();
        const QString sizes = m_inputSize > 0
            ? tr("%1 → %2（%3%）").arg(formatSize(m_inputSize), formatSize(outSize))
                  .arg(qRound(outSize * 100.0 / m_inputSize))
            : formatSize(outSize);
        setState(tr("完了"), "ready");
        m_status->setText(tr("圧縮完了"));
        m_detail->setText(tr("%1　|　%2").arg(sizes, Encoders::label(result.encoder))
                          + (result.audioConverted ? tr("　|　音声は AAC に変換") : QString()));

        if (m_inputSize > 0 && outSize >= m_inputSize) {
            QMessageBox box(QMessageBox::Warning, tr("Slimdown"),
                            tr("圧縮したファイルのほうが元の動画より大きくなりました。\n\n"
                               "元の動画: %1\n圧縮後: %2\n\n"
                               "元の動画がすでに十分小さい可能性があります。圧縮したファイルを削除しますか？\n"
                               "（画質を「小さめ」にすると小さくなることがあります）")
                                .arg(formatSize(m_inputSize), formatSize(outSize)),
                            QMessageBox::NoButton, this);
            QPushButton* remove = box.addButton(tr("削除する"), QMessageBox::DestructiveRole);
            box.addButton(tr("残す"), QMessageBox::RejectRole);
            box.setDefaultButton(remove);
            box.exec();
            if (box.clickedButton() == remove) {
                QFile::remove(result.output);
                m_status->setText(tr("圧縮したファイルは大きくなったため削除しました"));
            }
            return;
        }

        QMessageBox box(QMessageBox::Information, tr("Slimdown"),
                        tr("圧縮が完了しました。\n\n%1\n\n保存先:\n%2")
                            .arg(sizes, QDir::toNativeSeparators(result.output)),
                        QMessageBox::NoButton, this);
        QPushButton* show = box.addButton(tr("フォルダーを開く"), QMessageBox::ActionRole);
        box.addButton(QMessageBox::Ok);
        box.exec();
        if (box.clickedButton() == show)
            showInExplorer(result.output);
        return;
    }
    case CompressResult::Cancelled:
        m_progress->setValue(0);
        setState(tr("中止"));
        if (result.partialKept) {
            m_status->setText(tr("中止しました（途中までの動画を保存しました）"));
            m_detail->setText(QDir::toNativeSeparators(result.output));
        } else {
            m_status->setText(tr("中止しました"));
            m_detail->clear();
        }
        return;
    case CompressResult::Failed: {
        m_progress->setValue(0);
        setState(tr("エラー"), "live");
        m_status->setText(tr("エラーが発生しました"));
        m_detail->setText(result.message);
        QMessageBox box(QMessageBox::Critical, tr("Slimdown"),
                        tr("%1\n\n動画が壊れているか、対応していない形式の可能性があります。"
                           "「詳細を表示」で原因を確認できます。")
                            .arg(result.message),
                        QMessageBox::Ok, this);
        box.setDetailedText(result.details);
        box.exec();
        return;
    }
    }
}

void MainWindow::setRunning(bool running)
{
    const bool ready = m_probed && !m_available.isEmpty();
    m_startButton->setEnabled(!running && ready);
    m_cancelButton->setEnabled(running);
    m_inputButton->setEnabled(!running);
    m_outputButton->setEnabled(!running);
    m_outputClearButton->setEnabled(!running);
    m_qualityCombo->setEnabled(!running);
    m_encoderCombo->setEnabled(!running && ready);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (m_compressor->isRunning()) {
        const auto answer = QMessageBox::question(
            this, tr("Slimdown"),
            tr("圧縮中です。中止して終了しますか？\n（ここまでの動画は保存されます）"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            event->ignore();
            return;
        }
        m_closing = true;
        m_status->setText(tr("終了しています…"));
        m_compressor->abortAndWait(8000);
    }
    event->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event)
{
    if (!m_compressor->isRunning() && event->mimeData()->hasUrls()
        && event->mimeData()->urls().first().isLocalFile())
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* event)
{
    const QString path = event->mimeData()->urls().first().toLocalFile();
    if (QFileInfo(path).isFile())
        setInputFile(path);
}

void MainWindow::showAbout()
{
    QMessageBox::about(
        this, tr("Slimdown について"),
        tr("<h3>Slimdown %1</h3>"
           "<p>動画を小さく圧縮するアプリです。</p>"
           "<p>%2<br>配布: %3</p>"
           "<p>このプログラムは GNU General Public License version 3 で提供されます。"
           "保証はありません。</p>"
           "<p>圧縮には <a href=\"https://ffmpeg.org/\">FFmpeg</a>（GPL 2.0 以降）を、画面には "
           "<a href=\"https://www.qt.io/\">Qt</a>（LGPLv3）を使っています。"
           "詳しくは「ヘルプ」→「ライセンス情報」をご覧ください。</p>")
            .arg(QStringLiteral(SLIMDOWN_VERSION), QStringLiteral(SLIMDOWN_COPYRIGHT),
                 QStringLiteral(SLIMDOWN_COMPANY)));
}

void MainWindow::openLicenses()
{
    const QString dir = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("licenses"));
    if (!QFileInfo(dir).isDir()) {
        QMessageBox::information(this, tr("Slimdown"), tr("ライセンス情報のフォルダーが見つかりません。\n%1")
                                                           .arg(QDir::toNativeSeparators(dir)));
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}
