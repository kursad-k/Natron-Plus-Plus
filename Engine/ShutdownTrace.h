#ifndef NATRON_ENGINE_SHUTDOWNTRACE_H
#define NATRON_ENGINE_SHUTDOWNTRACE_H

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QThread>

namespace NatronShutdownTrace {

inline void write(const QString& phase)
{
    const QString directory = qEnvironmentVariable("NATRON_SHUTDOWN_TRACE_DIR");
    if ( directory.isEmpty() || !QFileInfo(directory).isDir() ) {
        return;
    }
    QFile file( QDir(directory).filePath(QString::fromUtf8("shutdown-%1.log").arg(QCoreApplication::applicationPid())) );
    if ( !file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text) ) {
        return;
    }
    QString boundedPhase = phase.left(512);
    boundedPhase.replace(QLatin1Char('\r'), QLatin1Char(' '));
    boundedPhase.replace(QLatin1Char('\n'), QLatin1Char(' '));
    const QString line = QString::fromUtf8("%1 thread=0x%2 %3\n")
        .arg( QDateTime::currentDateTimeUtc().toString(QString::fromUtf8("yyyy-MM-ddTHH:mm:ss.zzzZ")) )
        .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16)
        .arg(boundedPhase);
    file.write(line.toUtf8());
    file.flush();
    file.close();
}

inline void write(const char* phase)
{
    write(QString::fromUtf8(phase));
}

} // namespace NatronShutdownTrace

#endif // NATRON_ENGINE_SHUTDOWNTRACE_H
