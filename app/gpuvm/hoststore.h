#pragma once

#include <QHash>
#include <QLockFile>
#include <QScopedPointer>
#include <QSettings>
#include <QString>
#include <QVector>

class NvComputer;

namespace GpuVM {

// The saved hosts are shared by every viewer GpuVM starts (one per machine, plus pairing runs). Each one writes
// them merged with what the others wrote, so a viewer that stays open never puts back a host another one forgot
// or drops a pairing another one made.
class HostStore
{
public:
    // Held while hosts are read and written, across processes.
    class Lock
    {
    public:
        explicit Lock(const QSettings& settings);
    private:
        QScopedPointer<QLockFile> m_File;
    };

    // The hosts saved in this array now, by uuid.
    static QHash<QString, NvComputer> read(QSettings& settings, const char* array);

    // A host this process and another changed since this process last saved it: each field this process changed
    // is this process's, every other one is what is on disk.
    static NvComputer merge(const NvComputer& base, const NvComputer& ours, const NvComputer& disk);

    // Replaces the array with these hosts.
    static void write(QSettings& settings, const char* array, const QVector<NvComputer>& hosts);

    // `forget --gpuvm-host-id <uuid>`: removes that host, its pinned certificate with it. 0 when it is gone.
    static int forget(const QString& uuid);
};

}
