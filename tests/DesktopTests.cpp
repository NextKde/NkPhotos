// SPDX-License-Identifier: GPL-3.0-only
#include "ShareBridge.h"
#include "EditorBridge.h"
#include <QScopeGuard>
#include <QDBusConnectionInterface>
#include <QDBusContext>
#include <QDBusObjectPath>
#include <QDBusUnixFileDescriptor>
#include <QDesktopServices>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QWindow>
#include <QtTest>
#include <fcntl.h>
#include <unistd.h>

class FileManagerMock : public QObject {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.freedesktop.FileManager1")
public:
  QStringList uris;
public slots:
  void ShowItems(const QStringList &items, const QString &) { uris = items; }
};

class PortalMock : public QObject, protected QDBusContext {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.freedesktop.portal.OpenURI")
public:
  QString parentHandle;
  QByteArray bytes;
  QVariantMap options;
  int accessMode = -1;
  uint response = 0;
public slots:
  QDBusObjectPath OpenFile(const QString &parent,
                           const QDBusUnixFileDescriptor &fd,
                           const QVariantMap &values) {
    parentHandle = parent;
    options = values;
    accessMode = fcntl(fd.fileDescriptor(), F_GETFL) & O_ACCMODE;
    QFile file;
    if (file.open(dup(fd.fileDescriptor()), QIODevice::ReadOnly,
                  QFileDevice::AutoCloseHandle))
      bytes = file.readAll();
    QString sender = message().service().mid(1);
    sender.replace('.', '_');
    const QString path = "/org/freedesktop/portal/desktop/request/" + sender +
                         '/' + values.value("handle_token").toString();
    auto signal = QDBusMessage::createSignal(
        path, "org.freedesktop.portal.Request", "Response");
    signal << response << QVariantMap{};
    // Deliver the response before returning the request path, as a fast portal
    // can.
    connection().send(signal);
    return QDBusObjectPath(path);
  }
};

// The private session bus deliberately has no real editor or activation files.
class DocumentsMock : public QObject {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.freedesktop.portal.Documents")
public:
  QString recipient;
  QStringList permissions;
  QString document;
  QString filePath;
  int accessMode = -1;
  bool reuse = false;
  bool persistent = false;
  QString mountPoint;
public slots:
  QString Add(const QDBusUnixFileDescriptor &fd, bool reuseExisting, bool persist) {
    accessMode = fcntl(fd.fileDescriptor(), F_GETFL) & O_ACCMODE;
    reuse = reuseExisting;
    persistent = persist;
    filePath = QFileInfo(QString("/proc/self/fd/%1").arg(fd.fileDescriptor())).symLinkTarget();
    return "test-copy";
  }
  void GrantPermissions(const QString &id, const QString &app, const QStringList &grants) {
    document = id;
    recipient = app;
    permissions = grants;
  }
  QByteArray GetMountPoint() { return QFile::encodeName(mountPoint) + char(0); }
};

class DesktopTests : public QObject {
  Q_OBJECT
  QTemporaryDir scratch;
  FileManagerMock fileManager;
  PortalMock portal;
  QUrl openedFolder;
  QUrl source;
public slots:
  void captureFolder(const QUrl &url) { openedFolder = url; }
private slots:
  void initTestCase() {
    QVERIFY2(qEnvironmentVariableIsSet("NKPHOTOS_PRIVATE_TEST_BUS"),
             "Run using the CTest private bus wrapper");
    QVERIFY(scratch.isValid());
    const auto bus = QDBusConnection::sessionBus();
    QVERIFY(bus.isConnected());
    QVERIFY(!bus.interface()
                 ->isServiceRegistered("org.freedesktop.FileManager1")
                 .value());
    QVERIFY(!bus.interface()
                 ->isServiceRegistered("org.freedesktop.portal.Desktop")
                 .value());
    const QString path =
        scratch.path() + QString::fromUtf8("/中文 % #\nphoto.png");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("synthetic desktop handoff");
    file.close();
    source = QUrl::fromLocalFile(path);
    QVERIFY(QDBusConnection::sessionBus().registerService(
        "org.freedesktop.portal.Desktop"));
    QVERIFY(QDBusConnection::sessionBus().registerObject(
        "/org/freedesktop/portal/desktop", &portal,
        QDBusConnection::ExportAllSlots));
    QDesktopServices::setUrlHandler("file", this, "captureFolder");
  }
  void missingEditorPreservesOriginalAndCopy_data() {
    QTest::addColumn<QString>("relativePath");
    QTest::newRow("regular destination needs writable Add") << "outside.png";
    QTest::newRow("SaveFile returns a single document") << "doc/abc123/copy.png";
    QTest::newRow("never grant a directory document") << "doc/def456/Edits/copy.png";
  }
  void missingEditorPreservesOriginalAndCopy() {
    QFETCH(QString, relativePath);
    const auto copyPath = scratch.filePath(relativePath);
    QVERIFY(QDir().mkpath(QFileInfo(copyPath).absolutePath()));
    auto bus = QDBusConnection::sessionBus();
    QVERIFY(!bus.interface()->isServiceRegistered("org.nextkde.nkshot").value());
    DocumentsMock documents;
    documents.mountPoint = scratch.filePath("doc");
    QVERIFY(QDir().mkpath(documents.mountPoint));
    QVERIFY(bus.registerService("org.freedesktop.portal.Documents"));
    const QString path = "/org/freedesktop/portal/documents";
    QVERIFY(bus.registerObject(path, &documents, QDBusConnection::ExportAllSlots));
    // Exercise only the portal path, never an installed executable.
    const auto previous = qgetenv("FLATPAK_ID");
    qputenv("FLATPAK_ID", "org.nextks.photos");
    auto cleanup = qScopeGuard([&] {
      bus.unregisterObject(path);
      bus.unregisterService("org.freedesktop.portal.Documents");
      if (previous.isNull())
        qunsetenv("FLATPAK_ID");
      else
        qputenv("FLATPAK_ID", previous);
    });
    EditorBridge bridge;
    QSignalSpy copies(&bridge, &EditorBridge::copyCreated);
    bridge.editCopy(source, QUrl::fromLocalFile(copyPath));
    QTRY_COMPARE_WITH_TIMEOUT(copies.size(), 1, 15000);
    QVERIFY(!bridge.busy());
    const auto copy = copies.first().first().toUrl().toLocalFile();
    QCOMPARE(copy, copyPath);
    QVERIFY(copy != source.toLocalFile());
    if (relativePath.startsWith("doc/")) {
      // A document-portal FD can appear deleted to a second Add.
      QVERIFY(documents.filePath.isEmpty());
    } else {
      QCOMPARE(documents.filePath, QFileInfo(copy).canonicalFilePath());
      QCOMPARE(documents.accessMode, O_RDWR);
      QVERIFY(documents.reuse);
      QVERIFY(documents.persistent);
    }
    if (relativePath.contains("/Edits/")) {
      QVERIFY(bridge.message().contains("could not share"));
      QVERIFY(documents.recipient.isEmpty());
    } else {
      QVERIFY2(bridge.message().contains("NkShot is unavailable"), qPrintable(bridge.message()));
      QCOMPARE(documents.document, relativePath.startsWith("doc/") ? QString("abc123") : QString("test-copy"));
      QCOMPARE(documents.recipient, QString("org.nextkde.nkshot"));
      QCOMPARE(documents.permissions, QStringList({"read", "write"}));
    }
    for (const auto &fileName : {copy, source.toLocalFile()}) {
      QFile file(fileName);
      QVERIFY(file.open(QIODevice::ReadOnly));
      QCOMPARE(file.readAll(), QByteArray("synthetic desktop handoff"));
    }
  }
  void showItemsPreservesLiteralPath() {
    auto bus = QDBusConnection::sessionBus();
    QVERIFY(bus.registerService("org.freedesktop.FileManager1"));
    QVERIFY(bus.registerObject("/org/freedesktop/FileManager1", &fileManager,
                               QDBusConnection::ExportAllSlots));
    ShareBridge bridge;
    QSignalSpy finished(&bridge, &ShareBridge::completed);
    bridge.showInFolder(source);
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(finished.first().first().toBool());
    QCOMPARE(fileManager.uris,
             QStringList{source.toString(QUrl::FullyEncoded)});
    QCOMPARE(QUrl(fileManager.uris.first()).toLocalFile(),
             source.toLocalFile());
    QVERIFY(openedFolder.isEmpty());
    bus.unregisterObject("/org/freedesktop/FileManager1");
    QVERIFY(bus.unregisterService("org.freedesktop.FileManager1"));
  }
  void missingFileManagerOpensContainingFolder() {
    ShareBridge bridge;
    QSignalSpy finished(&bridge, &ShareBridge::completed);
    bridge.showInFolder(source);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 7000);
    QVERIFY(finished.first().first().toBool());
    QCOMPARE(openedFolder, QUrl::fromLocalFile(scratch.path()));
    QVERIFY(!bridge.message().isEmpty());
  }
  void inaccessibleFilesAreNotDispatched() {
    ShareBridge bridge;
    QSignalSpy finished(&bridge, &ShareBridge::completed);
    openedFolder.clear();
    bridge.showInFolder(QUrl::fromLocalFile(scratch.path() + "/missing.png"));
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.first().first().toBool());
    QVERIFY(openedFolder.isEmpty());
    bridge.openWith(QUrl("https://example.invalid/photo.png"));
    QCOMPARE(finished.size(), 2);
    QVERIFY(!finished.last().first().toBool());
  }
  void chooserUsesReadOnlyDescriptorAndHandlesEarlyResponse_data() {
    QTest::addColumn<uint>("response");
    QTest::newRow("accepted") << uint(0);
    QTest::newRow("canceled") << uint(1);
    QTest::newRow("failed") << uint(2);
  }
  void chooserUsesReadOnlyDescriptorAndHandlesEarlyResponse() {
    QFETCH(uint, response);
    portal.response = response;
    QWindow window;
    window.resize(320, 180);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    ShareBridge bridge;
    QSignalSpy finished(&bridge, &ShareBridge::completed);
    bridge.openWith(source, &window);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 7000);
    QCOMPARE(finished.first().first().toBool(), response == 0);
    QVERIFY(!bridge.busy());
    QCOMPARE(portal.bytes, QByteArray("synthetic desktop handoff"));
    QCOMPARE(portal.accessMode, O_RDONLY);
    QCOMPARE(portal.options.value("ask").toBool(), true);
    QCOMPARE(portal.options.value("writable").toBool(), false);
    if (QGuiApplication::platformName().startsWith("wayland"))
      QVERIFY(portal.parentHandle.startsWith("wayland:") &&
              portal.parentHandle.size() > 8);
    else if (QGuiApplication::platformName() == "xcb")
      QCOMPARE(portal.parentHandle,
               QStringLiteral("x11:%1").arg(qulonglong(window.winId()), 0, 16));
    else
      QVERIFY(portal.parentHandle.isEmpty());
  }
  void cleanupTestCase() {
    QDesktopServices::unsetUrlHandler("file");
    auto bus = QDBusConnection::sessionBus();
    bus.unregisterObject("/org/freedesktop/portal/desktop");
    bus.unregisterService("org.freedesktop.portal.Desktop");
  }
};
QTEST_MAIN(DesktopTests)
#include "DesktopTests.moc"
