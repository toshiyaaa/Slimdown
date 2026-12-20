// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QList>
#include <QMainWindow>

#include "Compressor.h"
#include "Encoders.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    void setInputFile(const QString& path);

protected:
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void buildUi();
    void buildMenu();
    void probeEncoders();
    void onProbeFinished(const QList<Encoder>& available);
    void chooseInput();
    // Short state in the corner of the preview panel; tone: "", "busy", "ready" or "live".
    void setState(const QString& text, const char* tone = "");
    void chooseOutputDir();
    void startCompression();
    void onProgress(double percent, qint64 remainingSec);
    void onPreview(const QImage& image);
    void onFinished(const CompressResult& result);
    void setRunning(bool running);
    void showAbout();
    void openLicenses();
    QString outputPathFor(const QString& input) const;

    Compressor* m_compressor = nullptr;
    QString m_ffmpeg;
    QList<Encoder> m_available;
    bool m_probed = false;
    bool m_closing = false;
    qint64 m_inputSize = 0;

    QLineEdit* m_inputEdit = nullptr;
    QLineEdit* m_outputEdit = nullptr;
    QPushButton* m_inputButton = nullptr;
    QPushButton* m_outputButton = nullptr;
    QPushButton* m_outputClearButton = nullptr;
    QComboBox* m_qualityCombo = nullptr;
    QComboBox* m_encoderCombo = nullptr;
    QPushButton* m_startButton = nullptr;
    QPushButton* m_cancelButton = nullptr;
    QLabel* m_preview = nullptr;
    QLabel* m_state = nullptr;
    QLabel* m_status = nullptr;
    QProgressBar* m_progress = nullptr;
    QLabel* m_detail = nullptr;
};
