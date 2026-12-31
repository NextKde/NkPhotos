// SPDX-License-Identifier: GPL-3.0-only
#include "EditorBridge.h"
#include "LanguageSettings.h"
#include "PhotoLibrary.h"
#include <QDataStream>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class PhotoTests : public QObject {
    Q_OBJECT
private:
    QTemporaryDir profile;
    static QString image(const QString &directory, const QString &name, QColor color = Qt::blue) {
        const QString path = QDir(directory).filePath(name);
        QImage image(240,160,QImage::Format_ARGB32); image.fill(color);
        return image.save(path,"PNG") ? path : QString();
    }
    static ImageSource source(const QString &path) {
        QFileInfo info(path); return {path,info.size(),info.lastModified().toMSecsSinceEpoch()};
    }
private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("NkPhotosTests");
        QCoreApplication::setApplicationName("Synthetic");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,profile.path());
        QImageReader::setAllocationLimit(128);
    }
    void init() {
      QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                         profile.path() + '/' + QTest::currentTestFunction());
      QSettings().clear();
    }
    void languagePreferencesAndRegionalFormats() {
      QCOMPARE(LanguageSettings::resolve("system", {"zh-Hant-TW", "en-US"}),
               QString("en"));
      QCOMPARE(LanguageSettings::resolve("system", {"zh-Hans-CN", "en-US"}),
               QString("zh_CN"));
      QCOMPARE(LanguageSettings::resolve("system", {"fr-FR", "en-GB"}),
               QString("en"));
      QCOMPARE(LanguageSettings::resolve("en", {"zh-Hans-CN"}), QString("en"));
      const QLocale region;
      {
        LanguageSettings language("en", QCoreApplication::applicationDirPath());
        QVERIFY(!language.save("unsupported"));
        QVERIFY(language.save("zh_CN"));
        QCOMPARE(language.language(), QString("zh_CN"));
        QCOMPARE(language.activeLanguage(), QString("en"));
        QCOMPARE(
            QCoreApplication::translate("GalleryView", "%Ln items", nullptr, 1),
            QString("1 item"));
        QCOMPARE(
            QCoreApplication::translate("GalleryView", "%Ln items", nullptr, 2),
            QString("2 items"));
      }
      {
        LanguageSettings language({}, QCoreApplication::applicationDirPath());
        QCOMPARE(language.activeLanguage(), QString("zh_CN"));
        QCOMPARE(QCoreApplication::translate("Main", "All photos"),
                 QString::fromUtf8("所有照片"));
        QCOMPARE(QLocale(), region);
      }
      {
        LanguageSettings override("en", QCoreApplication::applicationDirPath());
        QCOMPARE(override.language(), QString("zh_CN"));
        QCOMPARE(override.activeLanguage(), QString("en"));
      }
      QCOMPARE(QSettings().value("language").toString(), QString("zh_CN"));
      const QLocale chinese("zh_CN"), english("en_US");
      QCOMPARE(PhotoLibrary::formatDateLabel("2026-11", chinese),
               QString::fromUtf8("2026年11月"));
      QCOMPARE(PhotoLibrary::formatDateLabel("2026-11", english),
               QString("November 2026"));
      QCOMPARE(PhotoLibrary::formatDateLabel("2026-11-13", english),
               english.toString(QDate(2026, 11, 13), QLocale::LongFormat));
      QCOMPARE(PhotoLibrary::formatDateLabel("invalid", chinese),
               QString("invalid"));
      QTemporaryDir images;
      PhotoLibrary model(std::make_shared<ImageRegistry>());
      model.openFiles({QUrl::fromLocalFile(image(images.path(), "date.png"))});
      QTRY_VERIFY(!model.loading());
      model.setDateView("months");
      const auto group = model.dateGroups().first().toMap();
      const QString key =
          model.selected().value("date").toDateTime().date().toString(
              "yyyy-MM");
      QCOMPARE(group.value("key").toString(), key);
      model.setDateFilter(key);
      QCOMPARE(model.dateFilter(), key);
      QCOMPARE(model.dateFilterLabel(), PhotoLibrary::formatDateLabel(key));
      QCOMPARE(model.selected().value("sizeLabel").toString(),
               region.formattedDataSize(
                   model.selected().value("bytes").toLongLong()));
    }
    void automaticMemoryLabelsAndOperationResults() {
      LanguageSettings language("zh_CN",
                                QCoreApplication::applicationDirPath());
      QTemporaryDir images, destination;
      for (int i = 0; i < 3; ++i)
        QVERIFY(
            !image(images.path(), QString("photo %1.png").arg(i)).isEmpty());
      PhotoLibrary model(std::make_shared<ImageRegistry>());
      model.addFolder(QUrl::fromLocalFile(images.path()));
      QTRY_VERIFY(!model.loading());
      QCOMPARE(model.memories().size(), 1);
      const auto memory = model.memories().first().toMap();
      const QString date = memory.value("dateKey").toString();
      QVERIFY(QDate::fromString(date, Qt::ISODate).isValid());
      QCOMPARE(memory.value("name").toString(), date);
      QCOMPARE(memory.value("label").toString(),
               PhotoLibrary::formatDateLabel(date));
      const auto ids = memory.value("ids").toStringList();
      const QString customName = "2001-02-03";
      model.updateMemory(memory.value("id").toString(), customName, ids,
                         ids.first(), 4, {}, true);
      QTRY_VERIFY(!model.loading());
      QCOMPARE(model.memories().first().toMap().value("name").toString(),
               customName);
      QCOMPARE(model.memories().first().toMap().value("label").toString(),
               customName);
      model.createMemory(date, ids);
      QTRY_VERIFY(!model.loading());
      QCOMPARE(model.memories().size(), 2);
      for (const auto &item : model.memories()) {
        const auto edited = item.toMap();
        QVERIFY(!edited.contains("dateKey"));
        QCOMPARE(edited.value("label"), edited.value("name"));
      }
      model.exportOriginals({ids.first()},
                            QUrl::fromLocalFile(destination.path()));
      QTRY_VERIFY(!model.loading());
      QCOMPARE(model.operationResults().size(), 1);
      const auto result = model.operationResults().first().toMap();
      QCOMPARE(result.value("status").toString(), QString("done"));
      QCOMPARE(result.value("statusLabel").toString(),
               QString::fromUtf8("已完成"));
      QCOMPARE(QDir(destination.path()).entryList(QDir::Files).size(), 1);
      QCOMPARE(QDir(images.path()).entryList(QDir::Files).size(), 3);
    }
    void startupFolderPersistsAndRespectsRemoval() {
      QTemporaryDir pictures;
      const auto original = image(pictures.path(), "startup photo.png");
      const auto url = QUrl::fromLocalFile(pictures.path());
      {
        PhotoLibrary model(std::make_shared<ImageRegistry>());
        QVERIFY(model.configureStartupFolder(true, url));
        QTRY_VERIFY(!model.loading());
        QTRY_COMPARE(model.rowCount(), 1);
        QCOMPARE(model.folder(), url);
        QVERIFY(QFileInfo::exists(original));
      }
      {
        PhotoLibrary model(std::make_shared<ImageRegistry>());
        QCOMPARE(model.startupFolder(), url);
        QVERIFY(model.startupFolderEnabled());
        model.openStartupFolder();
        QTRY_VERIFY(!model.loading());
        QTRY_COMPARE(model.rowCount(), 1);
        model.removeFolder(url);
        QVERIFY(!model.startupFolderEnabled());
        QTRY_VERIFY(!model.loading());
        QVERIFY(QFileInfo::exists(original));
      }
      {
        PhotoLibrary model(std::make_shared<ImageRegistry>());
        model.openStartupFolder();
        QTRY_VERIFY(!model.loading());
        QCOMPARE(model.mode(), QString("all"));
        QVERIFY(!model.configureStartupFolder(
            true, QUrl("https://example.com/photos")));
      }
      QSettings settings;
      settings.setValue("startupFolder/enabled", true);
      settings.setValue("startupFolder/path", pictures.path() + "/absent");
      settings.sync();
      PhotoLibrary missing(std::make_shared<ImageRegistry>());
      missing.openStartupFolder();
      QTRY_VERIFY(!missing.loading());
      QCOMPARE(missing.mode(), QString("all"));
      QVERIFY(!QFileInfo::exists(pictures.path() + "/absent"));
    }
    void scannerUsesLiteralPathsAndDoesNotRecurse() {
        QTemporaryDir dir;
        const auto original = image(dir.path(),"中文 % #\nphoto.png");
        QVERIFY(!original.isEmpty());
        QVERIFY(QDir(dir.path()).mkdir("nested"));
        QVERIFY(!image(dir.path()+"/nested","hidden.png").isEmpty());
        QVERIFY(QFile::link(original,dir.path()+"/symlink.png"));
        const auto result = PhotoLibrary::scan({dir.path()}, {}, {"png"},std::make_shared<std::atomic_bool>(false));
        QCOMPARE(result.entries.size(),1);
        QCOMPARE(result.entries.first().url.toLocalFile(),original);
        const auto decoded = ImageProvider::decode(result.entries.first().source,{80,80});
        QVERIFY(!decoded.isNull());
        QVERIFY(decoded.width() <= 80 && decoded.height() <= 80);
    }
    void cancellationAndUnavailableAreExplicit() {
        QTemporaryDir dir;
        image(dir.path(),"sample.png");
        auto cancelled = PhotoLibrary::scan({dir.path()}, {}, {"png"},std::make_shared<std::atomic_bool>(true));
        QVERIFY(cancelled.entries.isEmpty());
        auto missing = PhotoLibrary::scan({dir.path()+"/absent"}, {}, {"png"},std::make_shared<std::atomic_bool>(false));
        QCOMPARE(missing.unavailable.size(),1);
    }
    void changedAndCorruptFilesAreNotDecodedAsOldVersion() {
        QTemporaryDir dir;
        const auto path = image(dir.path(),"photo.png");
        const auto old = source(path);
        QFile file(path); QVERIFY(file.open(QIODevice::Append)); file.write("changed"); file.close();
        QVERIFY(ImageProvider::decode(old,{80,80}).isNull());
        QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate)); file.write("not an image"); file.close();
        QVERIFY(ImageProvider::decode(source(path),{80,80}).isNull());
    }
    void providerOnlyLoadsRegisteredFiles() {
        QTemporaryDir dir; const auto path = image(dir.path(),"sample.png");
        auto registry = std::make_shared<ImageRegistry>();
        ImageProvider provider(registry); QSize size;
        const auto entry = source(path); const auto key = ImageProvider::token(entry);
        QVERIFY(provider.requestImage(key+"/thumb",&size,{50,50}).isNull());
        registry->sources.insert(key,entry);
        QVERIFY(!provider.requestImage(key+"/thumb",&size,{50,50}).isNull());
        registry->sources.clear();
        QVERIFY(provider.requestImage(key+"/thumb",&size,{50,50}).isNull());
    }
    void previewBudgetsRejectLargeFilesAndDimensions() {
        QTemporaryDir dir;
        const auto path=image(dir.path(),"large.png");
        QFile sparse(path); QVERIFY(sparse.open(QIODevice::ReadWrite));
        QVERIFY(sparse.resize(64*1024*1024+1)); sparse.close();
        QVERIFY(ImageProvider::decode(source(path),{80,80}).isNull());
        const QString huge=dir.path()+"/huge.bmp";
        QFile header(huge); QVERIFY(header.open(QIODevice::WriteOnly));
        QDataStream stream(&header); stream.setByteOrder(QDataStream::LittleEndian);
        stream << quint16(0x4d42) << quint32(54) << quint32(0) << quint32(54)
               << quint32(40) << qint32(50000) << qint32(50000)
               << quint16(1) << quint16(24) << quint32(0) << quint32(0)
               << qint32(0) << qint32(0) << quint32(0) << quint32(0);
        header.close();
        QVERIFY(ImageProvider::decode(source(huge),{80,80}).isNull());
    }
    void editingCopyOpensAheadOfPendingRefresh() {
        QTemporaryDir sourceDir, edits;
        auto original = QUrl::fromLocalFile(image(sourceDir.path(), "original.png"));
        const auto copy = QUrl::fromLocalFile(edits.filePath("edited.png"));
        QVERIFY(EditorBridge::createCopy(original, copy).error.isEmpty());
        PhotoLibrary model(std::make_shared<ImageRegistry>());
        QTRY_VERIFY(!model.loading());
        model.addFolder(QUrl::fromLocalFile(sourceDir.path()));
        QTRY_VERIFY_WITH_TIMEOUT(!model.loading(), 5000);
        QCOMPARE(model.rowCount(), 1);
        model.select(0);
        QSignalSpy opened(&model, &PhotoLibrary::viewRequested);
        bool indexedBeforeOpen = false, resumed = false;
        connect(&model, &PhotoLibrary::scannedCountChanged, this, [&] {
            if (!model.scannedCount()) return;
            if (opened.isEmpty()) indexedBeforeOpen = true;
            else resumed = true;
        });
        // Returning from the portal activates the window before the copy is ready.
        model.refresh();
        model.openEditingCopy(copy);
        QCOMPARE(model.selected().value("url").toUrl(), original);
        QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 5000);
        QCOMPARE(model.selected().value("url").toUrl(), copy);
        QVERIFY(!indexedBeforeOpen);
        QTRY_VERIFY_WITH_TIMEOUT(!model.loading(), 5000);
        QCOMPARE(opened.size(), 1);
        QVERIFY(resumed);
        QCOMPARE(model.selected().value("url").toUrl(), copy);
        // A late result must not reopen the viewer after navigation.
        model.openEditingCopy(copy);
        model.showCollection("all");
        QTRY_VERIFY_WITH_TIMEOUT(!model.loading(), 5000);
        QCOMPARE(opened.size(), 1);
        QCOMPARE(model.rowCount(), 1);
        model.select(0);
        QCOMPARE(model.selected().value("url").toUrl(), original);
    }
    void selectedFileIsRefreshedAfterExternalChange() {
        QTemporaryDir dir; const auto path=image(dir.path(),"changed.png");
        PhotoLibrary model(std::make_shared<ImageRegistry>());
        model.openFiles({QUrl::fromLocalFile(path)});
        QTRY_VERIFY_WITH_TIMEOUT(!model.loading(),5000);
        QCOMPARE(model.selectedIndex(),0);
        const QString initial=model.selected().value("imageSource").toString();
        QFile changed(path); QVERIFY(changed.open(QIODevice::Append));
        changed.write("external-change"); changed.close();
        QTRY_VERIFY_WITH_TIMEOUT(model.selected().value("imageSource").toString()!=initial,5000);
        QCOMPARE(model.selected().value("url").toUrl(),QUrl::fromLocalFile(path));
    }
    void foldersFavoritesAndRemovalPreserveOriginals() {
        QTemporaryDir dir; const auto path = image(dir.path(),"photo.png");
        auto registry = std::make_shared<ImageRegistry>();
        QString mediaId;
        {
            PhotoLibrary model(registry);
            model.addFolder(QUrl::fromLocalFile(dir.path()));
            QTRY_VERIFY_WITH_TIMEOUT(!model.loading(),5000);
            QCOMPARE(model.rowCount(),1);
            model.select(0); model.toggleFavorite();
            QTRY_VERIFY(!model.loading());
            QTRY_VERIFY(model.selected().value("favorite").toBool());
            mediaId = model.selected().value("id").toString();
        }
        {
          PhotoLibrary model(registry);
          model.showCollection("favorites");
          QTRY_VERIFY_WITH_TIMEOUT(!model.loading(), 5000);
          QCOMPARE(model.rowCount(), 1);
          model.removeFolder(QUrl::fromLocalFile(dir.path()));
          QTRY_VERIFY_WITH_TIMEOUT(!model.loading(), 5000);
          QVERIFY(QFileInfo::exists(path));
          QCOMPARE(model.folders().size(), 0);
          QCOMPARE(model.rowCount(), 0);
        }
        PhotoLibrary restored(registry);
        restored.showCollection("favorites");
        QTRY_VERIFY_WITH_TIMEOUT(!restored.loading(),5000);
        QCOMPARE(restored.rowCount(), 0);
        restored.addFolder(QUrl::fromLocalFile(dir.path()));
        QTRY_VERIFY_WITH_TIMEOUT(!restored.loading(), 5000);
        restored.showCollection("favorites");
        QCOMPARE(restored.rowCount(),1);
        restored.select(0);
        QCOMPARE(restored.selected().value("id").toString(), mediaId);
        QVERIFY(restored.selected().value("favorite").toBool());
        QVERIFY(QFileInfo::exists(path));
    }
    void successfulRescanClearsOnlySourceWarnings() {
        QTemporaryDir dir;
        const QString folder = dir.filePath("source");
        const QString restored = dir.filePath("restored");
        QVERIFY(QDir().mkdir(folder));
        QVERIFY(!image(folder, "sample.png").isEmpty());
        PhotoLibrary model(std::make_shared<ImageRegistry>());
        const QUrl url = QUrl::fromLocalFile(folder);
        model.addFolder(url);
        QTRY_VERIFY_WITH_TIMEOUT(!model.loading(), 5000);
        QCOMPARE(model.rowCount(), 1);
        model.select(0);
        const auto id = model.selected().value("id");
        QVERIFY(QDir().rename(folder, restored));
        model.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(!model.loading(), 5000);
        QVERIFY(model.message().contains("unavailable"));
        QVERIFY(!model.folders().first().toMap().value("available").toBool());
        model.relinkFolder(url, QUrl::fromLocalFile(restored));
        QTRY_VERIFY_WITH_TIMEOUT(!model.loading(), 5000);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.entry(id.toString()).value("available").toBool(), true);
        QVERIFY2(model.message().isEmpty(), qPrintable(model.message()));
        model.openFiles({QUrl("https://example.invalid/ignored")});
        const QString unrelated = model.message();
        QVERIFY(!unrelated.isEmpty());
        model.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(!model.loading(), 5000);
        QCOMPARE(model.message(), unrelated);
    }
    void firstFolderScanLoadsEightHundredFiles() {
        QTemporaryDir dir;
        const auto first = image(dir.path(), "sample.png");
        for (int i = 1; i < 800; ++i)
            QVERIFY(QFile::copy(first, dir.filePath(QString::number(i) + ".png")));
        PhotoLibrary model(std::make_shared<ImageRegistry>());
        QTRY_VERIFY_WITH_TIMEOUT(!model.loading(), 5000);
        QTimer heartbeat;
        QSignalSpy ticks(&heartbeat, &QTimer::timeout);
        heartbeat.start(5);
        model.addFolder(QUrl::fromLocalFile(dir.path()));
        QTRY_VERIFY_WITH_TIMEOUT(!model.loading(), 90000);
        QCOMPARE(model.rowCount(), 800);
        QVERIFY(ticks.size() > 0);
        QVERIFY2(model.message().isEmpty(), qPrintable(model.message()));
    }
    void canceledBatchKeepsCommittedItemsAndResumes() {
        QTemporaryDir root, dir;
        const auto first = image(dir.path(), "sample.png");
        for (int i = 1; i < 270; ++i)
            QVERIFY(QFile::copy(first, dir.filePath(QString::number(i) + ".png")));
        LibraryStore store(root.path());
        QVERIFY(store.open({}, {}));
        QVERIFY(store.addFolder(QUrl::fromLocalFile(dir.path())).error.isEmpty());
        const auto cancel = std::make_shared<std::atomic_bool>(false);
        int committed = 0;
        const auto partial = store.scanSources({"png"}, cancel, [&](int count) {
            committed = count;
            cancel->store(true);
        });
        QVERIFY(committed > 0 && committed <= 128);
        QCOMPARE(partial.entries.size(), committed);
        QVERIFY(partial.memories.isEmpty());
        const QString id = partial.entries.first().id;
        QVERIFY(store.setFlag({id}, "favorite", true).error.isEmpty());
        cancel->store(false);
        QList<int> counts;
        const auto complete = store.scanSources({"png"}, cancel, [&](int count) { counts.append(count); });
        QVERIFY(complete.error.isEmpty());
        QCOMPARE(complete.entries.size(), 270);
        QVERIFY(counts.size() >= 3);
        QCOMPARE(counts.last(), 270);
        int kept = 0;
        for (const auto &entry : complete.entries)
            if (entry.id == id && entry.favorite && entry.available) ++kept;
        QCOMPARE(kept, 1);
    }
    void rapidCollectionChangesDiscardStaleScans() {
        QTemporaryDir first,second;
        for(int i=0;i<50;++i) image(first.path(),QString::number(i)+".png");
        image(second.path(),"second.png");
        PhotoLibrary model(std::make_shared<ImageRegistry>());
        model.addFolder(QUrl::fromLocalFile(first.path()));
        model.addFolder(QUrl::fromLocalFile(second.path()));
        model.setSearch("second");
        QTRY_VERIFY_WITH_TIMEOUT(!model.loading(),5000);
        QCOMPARE(model.rowCount(),1);
        QCOMPARE(model.data(model.index(0),PhotoLibrary::NameRole).toString(),QString("second.png"));
    }
    void editingCopyDoesNotOverwriteOriginalOrSibling() {
        QTemporaryDir dir;
        const QString path = image(dir.path(),"source.png");
        QFile original(path); QVERIFY(original.open(QIODevice::ReadOnly)); const auto bytes = original.readAll(); original.close();
        const auto input = QUrl::fromLocalFile(path);
        EditorBridge bridge;
        const auto first = EditorBridge::createCopy(input, bridge.suggestedCopy(input));
        const auto second = EditorBridge::createCopy(input, bridge.suggestedCopy(input));
        QVERIFY(!EditorBridge::createCopy(input, input).error.isEmpty());
        QVERIFY(!EditorBridge::createCopy(input, first.copy).error.isEmpty());
        const auto link = dir.filePath("link.png");
        QVERIFY(QFile::link(path, link));
        QVERIFY(!EditorBridge::createCopy(input, QUrl::fromLocalFile(link)).error.isEmpty());
        QVERIFY(!EditorBridge::createCopy(input, QUrl::fromLocalFile(dir.filePath("bad.desktop"))).error.isEmpty());
        QVERIFY(first.error.isEmpty()); QVERIFY(second.error.isEmpty());
        QVERIFY(first.copy != second.copy); QVERIFY(first.copy.toLocalFile() != path);
        QFile copy(first.copy.toLocalFile()); QVERIFY(copy.open(QIODevice::ReadOnly)); QCOMPARE(copy.readAll(),bytes);
        QVERIFY(original.open(QIODevice::ReadOnly)); QCOMPARE(original.readAll(),bytes);
    }
};
QTEST_GUILESS_MAIN(PhotoTests)
#include "PhotoTests.moc"
