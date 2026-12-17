#pragma once
#include <QCoreApplication>
#include <QProcess>

// A detached peer must own its own AppImage mount, even after its parent exits.
namespace launcher {
inline QString portable()
{
    return qEnvironmentVariable("BATTERY_PORTABLE_LAUNCHER");
}

inline void prepare(QProcess& process, bool service, QStringList args = {})
{
    const auto image = portable();
    if (image.isEmpty()) {
        process.setProgram(QCoreApplication::applicationDirPath() +
                           (service ? "/battery-monitor-service" : "/battery-monitor"));
    } else {
        process.setProgram(image);
        if (service) args.prepend("--service");
        auto env = QProcessEnvironment::systemEnvironment();
        for (const auto key : {"APPDIR", "APPIMAGE", "ARGV0", "LD_LIBRARY_PATH", "BATTERY_PORTABLE_LAUNCHER"})
            env.remove(key);
        process.setProcessEnvironment(env);
    }
    process.setArguments(args);
}
}
