#pragma once

#include <QStringList>
#include <QThread>

#include <atomic>
#include <memory>
#include <vector>

class QIODevice;
class QProcess;

// Where a decoder thread puts FFmpeg's output. Shared between that thread and the player.
class DecodeBuffer
{
public:
    virtual ~DecodeBuffer() = default;
    // Moves what fits out of the process. Returns false while there is no room.
    virtual bool take(QIODevice &output) = 0;
    // Called after take() found no room. Returns early once there might be some.
    virtual void waitForRoom() { QThread::msleep(10); }
    virtual void cancel() { stop = true; }

    std::atomic_bool stop{false};
    // Set after the last byte was stored, so a reader that sees it has everything.
    std::atomic_bool done{false};
    std::atomic_bool failed{false};
};

// Reads long-lived FFmpeg processes, each on its own thread. A full buffer stops the
// reading, which blocks FFmpeg on its pipe until playback catches up. Cancelling a
// buffer returns at once and the thread cleans up its process by itself.
class DecoderThreads
{
public:
    ~DecoderThreads();
    void start(const QStringList &args, std::shared_ptr<DecodeBuffer> buffer);
    // Wider pipe for raw frames, and optionally a lower priority. Unix only.
    static void tune(QProcess &process, bool background = false);

private:
    struct Job {
        std::unique_ptr<QThread> thread;
        std::shared_ptr<DecodeBuffer> buffer;
    };
    std::vector<Job> m_jobs;
};
