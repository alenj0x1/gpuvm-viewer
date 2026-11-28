#include "hoststore.h"

#include "backend/nvcomputer.h"

#include <QDebug>

namespace GpuVM {

#define HOSTS_ARRAY "hosts"

HostStore::Lock::Lock(const QSettings& settings)
{
    if (settings.format() == QSettings::NativeFormat) {
        return;
    }
    m_File.reset(new QLockFile(settings.fileName() + ".hosts-lock"));
    // A viewer that died holding it leaves a stale lock, which QLockFile takes over after this long.
    m_File->setStaleLockTime(15000);
    if (!m_File->tryLock(10000)) {
        qWarning() << "GpuVM: saving the hosts without their lock:" << m_File->error();
        m_File.reset();
    }
}

QHash<QString, NvComputer> HostStore::read(QSettings& settings, const char* array)
{
    QHash<QString, NvComputer> hosts;
    int count = settings.beginReadArray(array);
    for (int i = 0; i < count; i++) {
        settings.setArrayIndex(i);
        NvComputer computer(settings);
        if (!computer.uuid.isEmpty()) {
            hosts.insert(computer.uuid, computer);
        }
    }
    settings.endArray();
    return hosts;
}

NvComputer HostStore::merge(const NvComputer& base, const NvComputer& ours, const NvComputer& disk)
{
    NvComputer merged = disk;
#define TAKE_OURS(field) if (!(ours.field == base.field)) merged.field = ours.field
    TAKE_OURS(name);
    TAKE_OURS(hasCustomName);
    TAKE_OURS(macAddress);
    TAKE_OURS(localAddress);
    TAKE_OURS(remoteAddress);
    TAKE_OURS(ipv6Address);
    TAKE_OURS(manualAddress);
    TAKE_OURS(serverCert);
    TAKE_OURS(isNvidiaServerSoftware);
    TAKE_OURS(appList);
#undef TAKE_OURS
    return merged;
}

void HostStore::write(QSettings& settings, const char* array, const QVector<NvComputer>& hosts)
{
    settings.remove(array);
    settings.beginWriteArray(array);
    for (int i = 0; i < hosts.count(); i++) {
        settings.setArrayIndex(i);
        hosts[i].serialize(settings, true);
    }
    settings.endArray();
}

int HostStore::forget(const QString& uuid)
{
    if (uuid.isEmpty()) {
        return 2;
    }
    QSettings settings;
    Lock lock(settings);
    settings.sync();
    QHash<QString, NvComputer> hosts = read(settings, HOSTS_ARRAY);
    QVector<NvComputer> kept;
    bool found = false;
    for (const NvComputer& computer : std::as_const(hosts)) {
        if (computer.uuid.compare(uuid, Qt::CaseInsensitive) == 0) {
            found = true;
        }
        else {
            kept.append(computer);
        }
    }
    if (found) {
        write(settings, HOSTS_ARRAY, kept);
        settings.sync();
    }
    return settings.status() == QSettings::NoError ? 0 : 1;
}

}
