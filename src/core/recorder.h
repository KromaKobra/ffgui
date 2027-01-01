#pragma once

#include <QDateTime>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// Records what an output device plays into a lossless file. One FFmpeg process writes the
// file and reports the level. Knows nothing about the timeline.
class Recorder : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // {text, value} for each output. The system default comes first, with an empty value.
    // A chosen device that is unplugged stays in the list.
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString device READ device WRITE setDevice NOTIFY deviceChanged)
    Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY folderChanged)
    // True until the file is complete, which is shortly after stop().
    Q_PROPERTY(bool recording READ recording NOTIFY recordingChanged)
    Q_PROPERTY(bool stopping READ stopping NOTIFY recordingChanged)
    Q_PROPERTY(double seconds READ seconds NOTIFY progressed)
    // The peak of the last 50 ms in dB. Silence is -100.
    Q_PROPERTY(double level READ level NOTIFY progressed)
    // Whether the current recording holds anything but silence.
    Q_PROPERTY(bool heard READ heard NOTIFY progressed)
    // Seconds since the last sound.
    Q_PROPERTY(double quiet READ quiet NOTIFY progressed)
    // The name of the device being recorded. It stays the same when the system default changes.
    Q_PROPERTY(QString source READ source NOTIFY recordingChanged)
    // The last finished recording.
    Q_PROPERTY(QUrl file READ file NOTIFY fileChanged)

public:
    struct Output {
        QString id;
        QString name;
        bool isDefault = false;
    };

    explicit Recorder(QObject *parent = nullptr);
    // Finishes a running recording, which can take a moment.
    ~Recorder() override;

    // The devices that exist now. Losing the one being recorded ends the recording.
    void setOutputs(const QList<Output> &outputs);
    static QStringList arguments(const QStringList &input, const QString &file);
    // What went wrong, from the messages of FFmpeg.
    static QString explain(const QString &log, const QString &device);
    // A path in the folder that is still free.
    static QString pathFor(const QString &folder, const QDateTime &time);

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();

    QVariantList devices() const;
    QString device() const { return m_device; }
    void setDevice(const QString &id);
    QString folder() const { return m_folder; }
    void setFolder(const QString &folder);
    bool recording() const { return m_recording; }
    bool stopping() const { return m_stopping; }
    double seconds() const { return m_seconds; }
    double level() const { return m_level; }
    bool heard() const { return m_heard; }
    double quiet() const { return m_seconds - m_lastSound; }
    QString source() const { return m_output.name; }
    QUrl file() const { return m_file; }

signals:
    void devicesChanged();
    void deviceChanged();
    void folderChanged();
    void recordingChanged();
    void progressed();
    void fileChanged();
    // The file can be opened. After a problem, failed() follows with the reason.
    void finished(const QUrl &file);
    void failed(const QString &reason);

private:
    static constexpr double silence = -100;
    const Output *find(const QString &id) const;
    void readProgress();
    void complete();

    QProcess m_process;
    // Ends an FFmpeg that does not react to stop().
    QTimer m_deadline;
    QList<Output> m_outputs;
    // The chosen device. It stays chosen while it is unplugged, so its name is kept too.
    QString m_device;
    QString m_deviceName;
    QString m_folder;
    // The device being recorded.
    Output m_output;
    QString m_path;
    // Why the recording ended without the user asking for it.
    QString m_reason;
    bool m_recording = false;
    bool m_stopping = false;
    double m_seconds = 0;
    double m_level = silence;
    bool m_heard = false;
    double m_lastSound = 0;
    // The end of the block whose level comes next.
    double m_block = 0;
    QUrl m_file;
};
