#include "decoder.h"

#include <QProcess>

#include <algorithm>

#ifdef Q_OS_UNIX
#include <fcntl.h>
#include <unistd.h>
#endif

void DecoderThreads::tune(QProcess &process, bool background)
{
#ifdef Q_OS_UNIX
    // Runs between fork and exec: only async-signal-safe calls belong here.
    process.setChildProcessModifier([background] {
#ifdef F_SETPIPE_SZ
        ::fcntl(STDOUT_FILENO, F_SETPIPE_SZ, 1 << 20);
#endif
        if (background && ::nice(10) == -1) { /* Keep the normal priority. */ }
    });
#else
    Q_UNUSED(process)
    Q_UNUSED(background)
#endif
}

static void decode(const QStringList &args, DecodeBuffer &buffer)
{
    QProcess process;
    DecoderThreads::tune(process);
    process.start("ffmpeg", args, QIODevice::ReadOnly);
    while (!buffer.stop) {
        // The short timeout only bounds how long a cancelled decoder lingers.
        if (!process.bytesAvailable() && !process.waitForReadyRead(50)) {
            if (process.state() == QProcess::NotRunning && !process.bytesAvailable()) break;
            continue;
        }
        if (!buffer.take(process)) buffer.waitForRoom();
    }
    if (buffer.stop) {
        process.kill();
        process.waitForFinished();
    } else {
        buffer.failed = process.error() == QProcess::FailedToStart
            || process.exitStatus() != QProcess::NormalExit || process.exitCode();
    }
    buffer.done = true;
}

void DecoderThreads::start(const QStringList &args, std::shared_ptr<DecodeBuffer> buffer)
{
    m_jobs.erase(std::remove_if(m_jobs.begin(), m_jobs.end(), [](const Job &job) {
        return job.thread->isFinished() && job.thread->wait();
    }), m_jobs.end());
    Job job{std::unique_ptr<QThread>(QThread::create([args, buffer] { decode(args, *buffer); })), buffer};
    job.thread->start();
    m_jobs.push_back(std::move(job));
}

DecoderThreads::~DecoderThreads()
{
    for (const auto &job : m_jobs) job.buffer->cancel();
    for (const auto &job : m_jobs) job.thread->wait();
}
