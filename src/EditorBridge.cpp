// SPDX-License-Identifier: GPL-3.0-only
#include "EditorBridge.h"
#include <QtConcurrentRun>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <QUuid>
#include <QProcess>
#include <QStandardPaths>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusUnixFileDescriptor>
#include <fcntl.h>
#include <sys/stat.h>

EditorBridge::EditorBridge(QObject *parent) : QObject(parent)
{
    connect(&m_job, &QFutureWatcher<EditorResult>::finished, this, [this] {
        const auto result = m_job.result();
        m_busy = false;
        m_message = result.error.isEmpty()
            ? tr("An editing copy was sent to NkShot. Save there, then return here. The original is unchanged.")
            : result.error;
        if (!result.copy.isEmpty()) emit copyCreated(result.copy);
        emit changed();
    });
}
EditorBridge::~EditorBridge() { m_job.waitForFinished(); }
QUrl EditorBridge::suggestedCopy(const QUrl &source) const
{
    const QFileInfo input(source.toLocalFile());
    const QString file = input.completeBaseName() + "-edited-" + QUuid::createUuid().toString(QUuid::Id128).left(8)
        + (input.suffix().isEmpty() ? QString() : "." + input.suffix());
    return QUrl::fromLocalFile(input.dir().filePath(file));
}
void EditorBridge::editCopy(const QUrl &source, const QUrl &destinationFile)
{
    if (m_busy) return;
    m_busy = true; m_message.clear(); emit changed();
    m_job.setFuture(QtConcurrent::run([source,destinationFile] { return launch(createCopy(source,destinationFile)); }));
}
EditorResult EditorBridge::createCopy(const QUrl &source, const QUrl &destinationFile)
{
    const QFileInfo input(source.toLocalFile()), destination(destinationFile.toLocalFile());
    if (!source.isLocalFile() || !destinationFile.isLocalFile() || !input.isFile() || input.isSymLink()
        || !destination.isAbsolute() || !input.isReadable() || input.size() > 64 * 1024 * 1024)
        return {{},tr("Cannot prepare an editing copy. Choose an accessible image and destination folder.")};
    const QString target = destination.absoluteFilePath();
    // A SaveFile overwrite confirmation must never authorize replacing an original or a sibling.
    if (destination.isSymLink() || input.suffix().compare(destination.suffix(), Qt::CaseInsensitive) != 0
        || !QFile::copy(input.absoluteFilePath(), target))
        return {{},tr("Could not save the editing copy. Choose a new filename with the original extension.")};
    QFileInfo after(input.absoluteFilePath());
    if (after.size() != input.size() || after.lastModified() != input.lastModified()) {
        return {QUrl::fromLocalFile(target),tr("The source changed while copying. The copy was kept but was not sent to NkShot.")};
    }
    return {QUrl::fromLocalFile(target),{}};
}
EditorResult EditorBridge::launch(EditorResult result)
{
    if (!result.error.isEmpty()) return result;
    auto fail = [&](const QString &message) { result.error = message; return result; };
    // Native launches preserve the exact argv and never execute a shell.
    if (!qEnvironmentVariableIsSet("FLATPAK_ID")) {
        const QString executable = QStandardPaths::findExecutable("nkshot");
        if (!executable.isEmpty()) {
            if (QProcess::startDetached(executable,{"--edit-existing",result.copy.toLocalFile()})) return result;
            return fail(tr("NkShot could not be started. Your editing copy is available in Opened images."));
        }
    }
    // Both sandboxed and host editors receive a document-portal path, never a
    // path private to this application's sandbox. The original is never exported.
    const auto unavailable = tr("The editing copy is no longer accessible.");
    const auto shareError = tr("The desktop could not share the editing copy. It remains available in Opened images.");
    const QFileInfo copy(result.copy.toLocalFile());
    QDBusUnixFileDescriptor fd;
    fd.giveFileDescriptor(::open(QFile::encodeName(copy.absoluteFilePath()).constData(),
                                 O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    struct stat st;
    if (!fd.isValid() || ::fstat(fd.fileDescriptor(), &st) != 0 || !S_ISREG(st.st_mode))
        return fail(unavailable);
    QDBusInterface documents("org.freedesktop.portal.Documents", "/org/freedesktop/portal/documents",
                             "org.freedesktop.portal.Documents",QDBusConnection::sessionBus());
    documents.setTimeout(5000);
    const QDBusReply<QByteArray> mount = documents.call("GetMountPoint");
    if (!mount.isValid()) return fail(shareError);
    QByteArray mountBytes = mount.value();
    if (mountBytes.endsWith('\0')) mountBytes.chop(1);
    const QDir root(QFile::decodeName(mountBytes));
    if (!root.isAbsolute() || root.isRoot() || mountBytes.contains('\0')) return fail(shareError);

    // SaveFile already exported exactly <mount>/<document-id>/<filename>.
    // Adding its FUSE fd again can fail after dentry invalidation. Never grant
    // the ID of a directory document, even if the requested file is inside it.
    const QString relative = root.relativeFilePath(copy.absoluteFilePath());
    QString id;
    if (!relative.startsWith("../") && relative != "..") {
        const auto parts = relative.split('/');
        if (parts.size() != 2 || parts.last() != copy.fileName()) return fail(shareError);
        id = parts.first();
    } else {
        // Ordinary local destinations need a writable fd for a writable grant.
        const QDBusReply<QString> added = documents.call("Add",QVariant::fromValue(fd),true,true);
        if (!added.isValid()) return fail(shareError);
        id = added.value();
    }
    if (id.isEmpty() || id == "." || id == ".." || id.contains('/')) return fail(shareError);
    const QDBusReply<void> grant = documents.call("GrantPermissions",id,"org.nextkde.nkshot",QStringList{"read","write"});
    if (!grant.isValid())
        return fail(tr("Could not grant NkShot access to the editing copy. The copy has been kept."));
    const QString shared = root.filePath(id + '/' + copy.fileName());
    QDBusInterface editor("org.nextkde.nkshot","/MainApplication","org.kde.KDBusService",QDBusConnection::sessionBus());
    editor.setTimeout(10000);
    const QDBusReply<int> opened = editor.call("CommandLine",QStringList{"nkshot","--edit-existing",shared},QString(),QVariantMap{});
    if (!opened.isValid() || opened.value() != 0)
        return fail(tr("NkShot is unavailable or could not open the copy. Install or start NkShot, then open the saved copy there."));
    return result;
}
