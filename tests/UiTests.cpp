// SPDX-License-Identifier: GPL-3.0-only
#include "EditorBridge.h"
#include "LanguageSettings.h"
#include "PhotoLibrary.h"
#include "ShareBridge.h"
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QInputMethodEvent>
#include <QJSValue>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

class UiTests : public QObject {
    Q_OBJECT
  private:
    static QList<QQuickItem *> namedItems(QQuickItem *root,
                                          const QString &name) {
      QList<QQuickItem *> items;
      if (root->objectName() == name)
        items.append(root);
      for (auto *child : root->childItems())
        items.append(namedItems(child, name));
      return items;
    }
    static QVariantList buttonLayout(QObject *controls) {
      const auto value = controls->property("buttonLayout");
      return value.canConvert<QJSValue>()
                 ? value.value<QJSValue>().toVariant().toList()
                 : value.toList();
    }
private slots:
  void cooperativeWindowControls() {
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
            import QtQuick
            import Nk.Photos
            KosWindowControlsHost {
                targetWindow: Window { visible: false }
                platformComponent: Component {
                    Item {
                        property var target
                        property var buttons
                        property bool active: false
                        property bool supported: true
                        property bool hoverGlyphs: false
                    }
                }
            }
        )",
                      QUrl());
    QScopedPointer<QObject> controls(component.create());
    QVERIFY2(controls, qPrintable(component.errorString()));
    auto *slot = controls->property("platformSlot").value<QObject *>();
    QVERIFY(slot);
    auto *controlItem = qobject_cast<QQuickItem *>(controls.data());
    QVERIFY(controlItem);
    QTRY_VERIFY(!namedItems(controlItem, "windowcloseButton").isEmpty());
    auto *close = namedItems(controlItem, "windowcloseButton").first();
    QTRY_COMPARE(buttonLayout(controls.data()).size(), 3);
    const auto layout = buttonLayout(controls.data());
    for (int i = 0; i < layout.size(); ++i) {
      const auto button = layout[i].toMap();
      QCOMPARE(button.value("x").toReal(), 4.0 + 28 * i);
      QCOMPARE(button.value("y").toReal(), 4.0);
      QCOMPARE(button.value("width").toReal(), 14.0);
      QCOMPARE(button.value("height").toReal(), 14.0);
    }
    QVERIFY(close->isEnabled());
    QCOMPARE(close->opacity(), 1.0);
    QVERIFY(!controls->property("hoverGlyphs").toBool());
    slot->setProperty("active", true);
    QTRY_VERIFY(controls->property("externalDrawing").toBool());
    QVERIFY(!close->isEnabled());
    QCOMPARE(close->opacity(), 0.0);
    QCOMPARE(controls->property("opacity").toReal(), 1.0);
    QCOMPARE(controls->property("width").toReal(), 78.0);
    slot->setProperty("active", false);
    QTRY_VERIFY(close->isEnabled());
    QCOMPARE(close->opacity(), 1.0);
    controls->setProperty("actions", QStringList{"close", "minimize"});
    QTRY_COMPARE(buttonLayout(controls.data()).size(), 2);
    QCOMPARE(
        buttonLayout(controls.data())[0].toMap().value("action").toString(),
        QString("close"));
    controls->setProperty("actions", QStringList{"minimize"});
    QTRY_COMPARE(buttonLayout(controls.data()).size(), 1);
    controls->setProperty("actions", QStringList{});
    QTRY_VERIFY(buttonLayout(controls.data()).isEmpty());
    controls->setProperty("actions", QStringList{"close"});
    QVERIFY(controls->setProperty(
        "platformComponent", QVariant::fromValue<QQmlComponent *>(nullptr)));
    QTRY_VERIFY(!controls->property("externalDrawing").toBool());
    QTRY_VERIFY(controls->property("platformSlot").value<QObject *>() ==
                nullptr);
    QTRY_VERIFY(!namedItems(controlItem, "windowcloseButton").isEmpty());
    close = namedItems(controlItem, "windowcloseButton").last();
    QVERIFY(close->isEnabled());
    QCOMPARE(close->opacity(), 1.0);
  }
    void galleryViewerAndKeyboard_data() {
        QTest::addColumn<bool>("chinese");
        QTest::addColumn<bool>("dark");
        QTest::addColumn<bool>("compact");
        QTest::newRow("english") << false << false << false;
        QTest::newRow("english-dark") << false << true << false;
        QTest::newRow("english-compact") << false << false << true;
        QTest::newRow("english-dark-compact") << false << true << true;
        QTest::newRow("chinese") << true << false << false;
        QTest::newRow("chinese-dark") << true << true << false;
        QTest::newRow("chinese-compact") << true << false << true;
        QTest::newRow("chinese-dark-compact") << true << true << true;
    }
    void galleryViewerAndKeyboard() {
        QFETCH(bool,chinese); QFETCH(bool,dark); QFETCH(bool,compact);
        QTemporaryDir scratch;
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,scratch.path()+"/profile");
        LanguageSettings language(chinese ? "zh_CN" : "en",
                                  QCoreApplication::applicationDirPath());
        if (chinese)
          QCOMPARE(QCoreApplication::translate("Main", "All photos"),
                   QString::fromUtf8("所有照片"));
        QDir().mkpath(scratch.path()+"/images");
        for (int i=0;i<9;++i) {
            QImage img(720,480,QImage::Format_RGB32);
            img.fill(QColor::fromHsv((i*36+180)%360,60,230));
            QPainter p(&img);
            p.setPen(Qt::NoPen); p.setBrush(QColor(255,235,180)); p.drawEllipse(QPoint(520,110),45,45);
            QPainterPath hills; hills.moveTo(0,360); hills.cubicTo(220,120,380,500,720,230); hills.lineTo(720,480); hills.lineTo(0,480);
            p.fillPath(hills,QColor::fromHsv((i*36+190)%360,110,140));
            if (i == 6) {
              for (int y = 0; y < img.height(); y += 8)
                for (int x = 0; x < img.width(); x += 8)
                  p.fillRect(x, y, 8, 8,
                             (x / 8 + y / 8) % 2 ? QColor("#f0e8d0")
                                                 : QColor("#253748"));
            } else if (i == 7)
              p.fillRect(img.rect(), QColor("#141820"));
            else if (i == 8)
              p.fillRect(img.rect(), QColor("#faf9f6"));
            p.setPen(i == 8 ? Qt::black : Qt::white);
            p.setFont(QFont("Sans", 22));
            p.drawText(30, 430, QString("NextKde · %1").arg(i + 1));
            p.end();
            QVERIFY(img.save(scratch.path()+QString("/images/Photo %1.png").arg(i+1)));
        }
        QImageReader::setAllocationLimit(128);
        auto registry=std::make_shared<ImageRegistry>();
        PhotoLibrary library(registry);
        EditorBridge editor;
        ShareBridge share;
        QQmlApplicationEngine engine;
        QStringList errors;
        connect(&engine,&QQmlEngine::warnings,this,[&](const QList<QQmlError> &warnings) {
            for (const auto &warning : warnings) errors.append(warning.toString());
        });
        engine.addImageProvider("photos",new ImageProvider(registry));
        engine.rootContext()->setContextProperty("photoLibrary",&library);
        engine.rootContext()->setContextProperty("editorBridge",&editor);
        engine.rootContext()->setContextProperty("shareBridge", &share);
        engine.rootContext()->setContextProperty("languageSettings", &language);
        engine.loadFromModule("Nk.Photos","Main");
        QVERIFY2(!engine.rootObjects().isEmpty(),qPrintable(errors.join('\n')));
        auto *window=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        auto *preferences=window->findChild<QObject *>("preferences");
        QVERIFY(preferences); preferences->setProperty("appearance",dark ? "dark" : "light");
        if (compact) { window->setWidth(740); window->setHeight(480); }
        library.addFolder(QUrl::fromLocalFile(scratch.path()+"/images"));
        QTRY_VERIFY_WITH_TIMEOUT(!library.loading(),5000);
        QCOMPARE(library.rowCount(),9);
        QTest::mouseMove(window, QPoint(10, 10));
        QTest::qWait(1200);
        const QString artifactRoot=qEnvironmentVariable("NKPHOTOS_ARTIFACT_DIR");
        const QString artifacts=artifactRoot.isEmpty() ? QString() : artifactRoot+'/'+QTest::currentDataTag();
        if (!artifacts.isEmpty()) { QDir().mkpath(artifacts); QVERIFY(window->grabWindow().save(artifacts+"/gallery.png")); }
        auto *header = window->findChild<QQuickItem *>("shellHeader");
        auto *grid = window->findChild<QQuickItem *>("photoGrid");
        auto *selector = window->findChild<QQuickItem *>("dateViewSelector");
        QVERIFY(header);
        QVERIFY(grid);
        QVERIFY(selector);
        auto bounds = [&](QQuickItem *item) {
          return item->mapRectToItem(
              window->contentItem(),
              QRectF(0, 0, item->width(), item->height()));
        };
        auto *sidebarPanel = window->findChild<QQuickItem *>("librarySidebar");
        QVERIFY(sidebarPanel);
        auto *plane = window->findChild<QQuickItem *>("sidebarPlane");
        auto *content = window->findChild<QQuickItem *>("contentPlane");
        QVERIFY(plane);
        QVERIFY(content);
        QVERIFY(plane->property("nativeBlurActive").isValid());
        QVERIFY(!plane->property("sampling").toBool());
        QCOMPARE(plane->property("tintStrength").toReal(), dark ? .92 : .90);
        QCOMPARE(content->property("color").value<QColor>().alpha(), 255);
        const int expectedAlpha = plane->property("nativeBlurActive").toBool()
                                    ? qRound((dark ? .92 : .90) * 255) : 255;
        QCOMPARE(plane->property("color").value<QColor>().alpha(), expectedAlpha);
        window->requestActivate();
        QTRY_VERIFY(window->isActive());
        QTest::keyClick(window, Qt::Key_B, Qt::ControlModifier);
        QTRY_VERIFY(!plane->isVisible());
        QCOMPARE(bounds(content).left(), 0.);
        QVERIFY(!plane->property("nativeBlurActive").toBool());
        QTest::keyClick(window, Qt::Key_B, Qt::ControlModifier);
        QTRY_VERIFY(plane->isVisible());
        QCOMPARE(bounds(content).left(), plane->width());
        const auto rows = namedItems(sidebarPanel, "libraryRow");
        QVERIFY(rows.size() >= 10);
        for (auto *row : rows) {
          auto *icon = row->findChild<QQuickItem *>("libraryRowIcon");
          auto *caption = row->findChild<QQuickItem *>("libraryRowCaption");
          auto *background = row->property("background").value<QQuickItem *>();
          QVERIFY(icon);
          QVERIFY(caption);
          QVERIFY(background);
          const qreal center = bounds(background).center().y();
          QVERIFY2(qAbs(bounds(icon).center().y() - center) < .51,
                   "Sidebar icon must center on its active background");
          QVERIFY2(qAbs(bounds(caption).center().y() - center) < .51,
                   "Sidebar caption must center on its active background");
          QVERIFY(caption->height() >= caption->implicitHeight());
          QCOMPARE(row->property("topPadding"), row->property("bottomPadding"));
        }
        auto *controls =
            window->findChild<QQuickItem *>("photosWindowControls");
        QVERIFY(controls);
        auto *platform = controls->property("platformSlot").value<QObject *>();
        qInfo() << "Window controls:" << QGuiApplication::platformName()
                << "supported"
                << (platform && platform->property("supported").toBool())
                << "active" << controls->property("compositorActive").toBool();
        if (qEnvironmentVariableIsSet("NKPHOTOS_REQUIRE_CONTROLS_MODULE")) {
          QVERIFY(platform);
          QVERIFY(controls->property("platformReady").toBool());
          QCOMPARE(platform->property("target").value<QObject *>(), controls);
        }
        if (qEnvironmentVariableIsSet("NKPHOTOS_REQUIRE_NATIVE_CONTROLS")) {
          QVERIFY(platform);
          QTRY_VERIFY_WITH_TIMEOUT(
              controls->property("compositorActive").toBool(), 5000);
        }
        // Check both sides of responsive breakpoints, including a collapsed
        // sidebar.
        for (const int width : {740, 849, 850, 899, 900, 993, 994, 1080, 1440}) {
          window->setWidth(width);
          for (const bool sidebar : {true, false}) {
            preferences->setProperty("sidebar", sidebar);
            QTest::qWait(80);
            const qreal inset = sidebar ? (width < 850 ? 174 : 194) : 0;
            QCOMPARE(bounds(content).left(), inset);
            QCOMPARE(bounds(content).right(), qreal(width));
            QCOMPARE(bounds(plane), QRectF(0, 0, inset, window->height()));
            QCOMPARE(plane->isVisible(), sidebar);
            if (!sidebar)
              QVERIFY(!plane->property("nativeBlurActive").toBool());
            auto *row = window->findChild<QQuickItem *>("headerRow");
            QVERIFY(row);
            qreal previousRight = -1;
            for (auto *child : row->childItems()) {
              if (!child->isVisible() || child->width() <= 0)
                continue;
              const QRectF rect = bounds(child);
              QVERIFY2(rect.left() >= previousRight - .5,
                       qPrintable(child->objectName() +
                                  " overlaps its previous action"));
              QVERIFY2(rect.right() <= window->width() + .5,
                       qPrintable(QString("%1 exceeds width %2, sidebar %3: %4")
                                      .arg(child->objectName())
                                      .arg(width)
                                      .arg(sidebar)
                                      .arg(rect.right())));
              QVERIFY(rect.top() >= 0 &&
                      rect.bottom() <= header->height() + .5);
              previousRight = rect.right();
            }
            QVERIFY(bounds(selector).right() <= window->width());
            QVERIFY(bounds(selector).bottom() <= header->height());
            if (!artifacts.isEmpty() &&
                ((width == 740 && !sidebar) || (width == 1440 && sidebar))) {
              QTest::mouseMove(window, QPoint(10, 10));
              QTest::qWait(100);
              QVERIFY(window->grabWindow().save(
                  artifacts + (sidebar ? "/wide.png" : "/collapsed.png")));
            }
          }
        }
        preferences->setProperty("sidebar", true);
        window->setWidth(compact ? 740 : 1080);
        QTest::qWait(100);
        auto *theme = engine.singletonInstance<QObject *>(
            qmlTypeId("Kos.Ui", 1, 0, "AppTheme"));
        QVERIFY(theme);
        for (const QString &fallback : {QString("reduced"), QString("solid")}) {
          theme->setProperty("reduceTransparency", fallback == "reduced");
          theme->setProperty("materialMode",
                             fallback == "solid" ? "solid" : "auto");
          QTRY_VERIFY(!window->property("translucentHeader").toBool());
          QTRY_VERIFY(!plane->property("nativeBlurActive").toBool());
          QCOMPARE(plane->property("color").value<QColor>().alpha(), 255);
          QCOMPARE(plane->opacity(), 1.0);
          QTest::qWait(100);
          if (!artifacts.isEmpty())
            QVERIFY(
                window->grabWindow().save(artifacts + '/' + fallback + ".png"));
        }
        theme->setProperty("reduceTransparency", false);
        theme->setProperty("materialMode", "auto");
        // Check the actual delegate, since GridView's origin also includes its
        // header.
        QVERIFY(QMetaObject::invokeMethod(grid, "positionViewAtBeginning"));
        library.select(0);
        QTest::qWait(100);
        auto *firstTile =
            qvariant_cast<QQuickItem *>(grid->property("currentItem"));
        QVERIFY(firstTile);
        const qreal initialY = grid->property("contentY").toReal();
        QVERIFY(bounds(grid).top() < header->height());
        QVERIFY2(bounds(firstTile).top() >= header->height(),
                 "Photos must start below the toolbar before scrolling");
        grid->setProperty("contentY", initialY + 80);
        QVERIFY(bounds(firstTile).top() < header->height());
        QTest::qWait(150);
        if (!artifacts.isEmpty())
          QVERIFY(window->grabWindow().save(artifacts + "/scrolled.png"));
        auto *gallery = window->findChild<QQuickItem *>("galleryView");
        QVERIFY(gallery);
        QVERIFY(QMetaObject::invokeMethod(gallery, "revealSelection"));
        QTRY_VERIFY(bounds(firstTile).top() >= header->height());
        auto *viewButton = window->findChild<QQuickItem *>("viewOptionsButton");
        QVERIFY(viewButton);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          bounds(viewButton).center().toPoint());
        auto *viewMenu = window->findChild<QObject *>("viewMenu");
        QVERIFY(viewMenu);
        QTRY_VERIFY(viewMenu->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(viewMenu, "close"));
        QTRY_VERIFY(!viewMenu->property("visible").toBool());
        auto *dialogs = window->findChild<QObject *>("libraryDialogs");
        QVERIFY(dialogs);
        if (!chinese && !dark && !compact) {
            // A reused native SaveFile helper can keep its first initial selection
            // even when selectedFile changes. Cancel must retire that helper.
            QStringList names;
            for (const auto &name : {QString("Photo 1.png"), QString("Other.jpg"), QString("Photo 1.png")}) {
                const auto source = QUrl::fromLocalFile(scratch.path() + "/images/" + name);
                const QVariantMap photo{{"url", source}};
                QVERIFY(QMetaObject::invokeMethod(dialogs, "editItem", Q_ARG(QVariant, photo)));
                QTRY_VERIFY(dialogs->property("anyOpen").toBool());
                QPointer<QObject> picker = dialogs->findChild<QObject *>("editCopyDialog");
                QVERIFY(picker);
                QTRY_VERIFY(picker->property("visible").toBool());
                const auto suggested = picker->property("selectedFile").toUrl().fileName();
                QVERIFY(suggested.startsWith(QFileInfo(name).completeBaseName() + "-edited-"));
                QCOMPARE(QFileInfo(suggested).suffix(), QFileInfo(name).suffix());
                QVERIFY(!names.contains(suggested));
                names << suggested;
                QVERIFY(QMetaObject::invokeMethod(picker, "reject"));
                QTRY_VERIFY(!dialogs->property("anyOpen").toBool());
                QTRY_VERIFY_WITH_TIMEOUT(picker.isNull(), 1000);
                QVERIFY(!editor.busy());
            }
        }
        QVERIFY(QMetaObject::invokeMethod(dialogs, "languagePreferences"));
        auto *languageDialog =
            window->findChild<QObject *>("languagePreferences");
        auto *languageChoice = window->findChild<QObject *>("languageChoice");
        auto *saveLanguage = window->findChild<QObject *>("saveLanguage");
        QVERIFY(languageDialog);
        QVERIFY(languageChoice);
        QVERIFY(saveLanguage);
        QTRY_VERIFY(languageDialog->property("visible").toBool());
        languageChoice->setProperty("currentIndex", chinese ? 2 : 1);
        QVERIFY(QMetaObject::invokeMethod(saveLanguage, "clicked"));
        QTRY_VERIFY(!languageDialog->property("visible").toBool());
        QCOMPARE(language.language(),
                 chinese ? QString("en") : QString("zh_CN"));
        QCOMPARE(language.activeLanguage(),
                 chinese ? QString("zh_CN") : QString("en"));
        // Preedit text belongs to the input method, including its Enter/Escape
        // handling.
        auto *search = window->findChild<QQuickItem *>("filenameSearch");
        QVERIFY(search);
        window->requestActivate();
        QTRY_VERIFY(window->isActive());
        search->forceActiveFocus();
        QInputMethodEvent preedit(QString::fromUtf8("中文"), {});
        QCoreApplication::sendEvent(search, &preedit);
        QVERIFY(search->property("inputMethodComposing").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(!window->property("viewing").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(search->hasActiveFocus());
        QInputMethodEvent commit;
        commit.setCommitString(QString::fromUtf8("中文"));
        QCoreApplication::sendEvent(search, &commit);
        QCOMPARE(library.search(), QString::fromUtf8("中文"));
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(library.search(), QString());
        QVERIFY(QMetaObject::invokeMethod(dialogs, "createAlbum",
                                          Q_ARG(QVariant, QVariantList{})));
        auto *nameDialog = window->findChild<QObject *>("collectionNameDialog");
        auto *nameField =
            window->findChild<QQuickItem *>("collectionNameField");
        QVERIFY(nameDialog);
        QVERIFY(nameField);
        QTRY_VERIFY(nameField->hasActiveFocus());
        QInputMethodEvent namePreedit(QString::fromUtf8("相簿"), {});
        QCoreApplication::sendEvent(nameField, &namePreedit);
        QVERIFY(nameField->property("inputMethodComposing").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(nameDialog->property("visible").toBool());
        QVERIFY(library.albums().isEmpty());
        QInputMethodEvent cancelPreedit;
        QCoreApplication::sendEvent(nameField, &cancelPreedit);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!nameDialog->property("visible").toBool());
        auto *dateBrowser = window->findChild<QQuickItem *>("dateBrowser");
        QVERIFY(dateBrowser);
        for (const QString &dateView : {QString("months"), QString("days")}) {
          library.setDateView(dateView);
          QTRY_VERIFY(dateBrowser->isVisible());
          QTRY_COMPARE(dateBrowser->property("count").toInt(), 1);
          QTest::qWait(150);
          const auto dateLabels = namedItems(dateBrowser, "dateGroupLabel");
          QVERIFY(!dateLabels.isEmpty());
          for (auto *label : dateLabels)
            QVERIFY(!label->property("truncated").toBool());
          if (!artifacts.isEmpty())
            QVERIFY(
                window->grabWindow().save(artifacts + '/' + dateView + ".png"));
        }
        library.setDateView("all");
        window->setProperty("browserPage", "albums");
        QTest::qWait(150);
        if (!artifacts.isEmpty())
          QVERIFY(window->grabWindow().save(artifacts + "/empty-albums.png"));
        library.createAlbum(QString::fromUtf8("合成相簿 · Synthetic album"),
                            {});
        QTRY_VERIFY(!library.loading());
        QCOMPARE(library.albums().size(), 1);
        QTest::qWait(150);
        if (!artifacts.isEmpty())
          QVERIFY(window->grabWindow().save(artifacts + "/albums.png"));
        window->setProperty("browserPage", "memories");
        QTRY_COMPARE(library.memories().size(), 1);
        QTest::qWait(150);
        if (!artifacts.isEmpty())
          QVERIFY(window->grabWindow().save(artifacts + "/memories.png"));
        auto *memoryEditor = window->findChild<QObject *>("memoryEditor");
        auto *memoryName = window->findChild<QQuickItem *>("memoryNameField");
        auto *saveMemory = window->findChild<QObject *>("saveMemory");
        QVERIFY(memoryEditor);
        QVERIFY(memoryName);
        QVERIFY(saveMemory);
        const auto memory = library.memories().first().toMap();
        QVERIFY(QMetaObject::invokeMethod(memoryEditor, "edit",
                                          Q_ARG(QVariant, memory)));
        QTRY_VERIFY(memoryEditor->property("visible").toBool());
        QCOMPARE(memoryName->property("text"), memory.value("label"));
        memoryName->forceActiveFocus();
        QInputMethodEvent memoryPreedit(QString::fromUtf8("回忆"), {});
        QCoreApplication::sendEvent(memoryName, &memoryPreedit);
        QVERIFY(memoryName->property("inputMethodComposing").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(memoryEditor->property("visible").toBool());
        QCoreApplication::sendEvent(memoryName, &cancelPreedit);
        QVERIFY(QMetaObject::invokeMethod(saveMemory, "clicked"));
        QTRY_VERIFY(!memoryEditor->property("visible").toBool());
        QTRY_VERIFY(!library.loading());
        QCOMPARE(library.memories().first().toMap().value("name"),
                 memory.value("name"));
        QVERIFY(QMetaObject::invokeMethod(window, "showCollection",
                                          Q_ARG(QVariant, "all"),
                                          Q_ARG(QVariant, QUrl())));
        QCOMPARE(library.rowCount(), 9);
        library.select(0);
        QVERIFY(QMetaObject::invokeMethod(window,"openSelected"));
        auto *picture=window->findChild<QQuickItem *>("fullImage");
        QVERIFY(picture);
        QTRY_COMPARE_WITH_TIMEOUT(picture->property("status").toInt(),1,5000);
        QCOMPARE(window->property("viewing").toBool(),true);
        QTRY_VERIFY(!plane->isVisible());
        QCOMPARE(plane->width(), 0.);
        QCOMPARE(bounds(content).left(), 0.);
        QVERIFY(!plane->property("nativeBlurActive").toBool());
        auto *viewer=window->findChild<QQuickItem *>("photoViewer");
        auto *zoom=window->findChild<QQuickItem *>("zoomArea");
        QVERIFY(viewer); QVERIFY(zoom);
        const double fitted=zoom->property("contentWidth").toDouble();
        QVERIFY(fitted>0);
        QVERIFY(QMetaObject::invokeMethod(viewer,"zoom",Q_ARG(QVariant,2.0)));
        QVERIFY(zoom->property("contentWidth").toDouble()>fitted);
        QVERIFY(QMetaObject::invokeMethod(zoom,"resetToDefaultSize"));
        QCOMPARE(zoom->property("contentWidth").toDouble(),fitted);
        window->requestActivate();
        QTRY_VERIFY(window->isActive());
        QTest::keyClick(window,Qt::Key_Right);
        QTRY_COMPARE(library.selectedIndex(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(picture->property("status").toInt(),1,5000);
        window->setProperty("infoVisible",true);
        QTest::qWait(300);
        if (!artifacts.isEmpty()) QVERIFY(window->grabWindow().save(artifacts+"/viewer.png"));
        auto *metadataTitle = window->findChild<QQuickItem *>("metadataTitle");
        QVERIFY(metadataTitle);
        metadataTitle->forceActiveFocus();
        QInputMethodEvent titlePreedit(QString::fromUtf8("标题"), {});
        QCoreApplication::sendEvent(metadataTitle, &titlePreedit);
        QVERIFY(metadataTitle->property("inputMethodComposing").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QTest::keyClick(window,Qt::Key_Escape);
        QVERIFY(window->property("infoVisible").toBool());
        QCoreApplication::sendEvent(metadataTitle, &cancelPreedit);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!window->property("infoVisible").toBool());
        // The gallery shortcut is gated by the popup and IME. Wait for the
        // real viewer to regain focus before delivering the second Escape.
        QTRY_VERIFY(!window->property("popupOpen").toBool());
        QTRY_VERIFY(!window->property("inputMethodComposing").toBool());
        QTRY_VERIFY(viewer->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_COMPARE(window->property("viewing").toBool(), false);
        QTRY_VERIFY(plane->isVisible());
        QCOMPARE(bounds(content).left(), plane->width());
        // Missing files are visible as unavailable, never replaced by another selection.
        const QUrl selected=library.selected().value("url").toUrl();
        QVERIFY(QFile::remove(selected.toLocalFile())); library.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(!library.loading(),5000);
        QCOMPARE(library.rowCount(), 9);
        QTRY_VERIFY(!library.selected().value("available").toBool());
        QCOMPARE(library.selected().value("url").toUrl(), selected);
        library.select(0);
        QVERIFY(QMetaObject::invokeMethod(window,"openSelected"));
        library.openFiles({QUrl::fromLocalFile(scratch.path()+"/images")});
        QTRY_VERIFY_WITH_TIMEOUT(!library.loading(),5000);
        QCOMPARE(window->property("viewing").toBool(),false);
        QVERIFY2(errors.isEmpty(),qPrintable(errors.join('\n')));
        window->close();
    }
};
int main(int argc,char **argv) {
    QGuiApplication app(argc,argv);
    QQuickWindow::setDefaultAlphaBuffer(true);
    app.setOrganizationName("NkPhotosTests"); app.setApplicationName("UiSynthetic");
    QQuickStyle::setStyle("Basic");
    UiTests test; return QTest::qExec(&test,argc,argv);
}
#include "UiTests.moc"
