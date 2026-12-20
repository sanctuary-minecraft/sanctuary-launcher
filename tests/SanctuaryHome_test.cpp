// SPDX-License-Identifier: GPL-3.0-only
#include <QApplication>
#include <QDir>
#include <QComboBox>
#include <QJsonObject>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QAbstractScrollArea>
#include <QFrame>
#include <QMainWindow>
#include <QMenu>
#include <QScopeGuard>
#include <QTextBrowser>
#include <QTextDocument>
#include "ui/SanctuaryWorkspace.h"
#include "ui/SanctuaryFeed.h"
#include <QJsonArray>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>
#include "ui/SanctuaryHome.h"
#include "ui/themes/BrightTheme.h"

class SanctuaryHomeTest : public QObject {
    Q_OBJECT
    static QPushButton* action(SanctuaryHome& home, const char* name) { return home.findChild<QPushButton*>(name); }
    static QLabel* label(SanctuaryHome& home, const char* name) { return home.findChild<QLabel*>(name); }
private slots:
    void lightThemeKeepsWhiteSurfacesOnDarkDesktops()
    {
        const auto original = QApplication::palette();
        const auto restore = qScopeGuard([original] { QApplication::setPalette(original); });
        QApplication::setPalette(QPalette(QColor("#24272b"), QColor("#1c2026")));

        BrightTheme theme;
        const auto palette = theme.colorScheme();
        QCOMPARE(palette.color(QPalette::Window), QColor(Qt::white));
        QCOMPARE(palette.color(QPalette::Base), QColor(Qt::white));
        QCOMPARE(palette.color(QPalette::ToolTipBase), QColor(Qt::white));
        QVERIFY(palette.color(QPalette::WindowText).lightness() < 60);
        QVERIFY(palette.color(QPalette::PlaceholderText).lightness() < 128);
    }

    void sanctuaryPagesFollowPaletteChanges()
    {
        const auto original = QApplication::palette();
        const auto restore = qScopeGuard([original] { QApplication::setPalette(original); });
        auto light = original;
        light.setColor(QPalette::Window, Qt::white);
        light.setColor(QPalette::WindowText, Qt::black);
        QApplication::setPalette(light);

        SanctuaryWorkspace workspace;
        auto* home = new SanctuaryHome(&workspace, SanctuaryHome::View::Setup);
        home->setEmbedded(true);
        workspace.setPages({home}, false);
        QVERIFY(workspace.selectPage("setup"));
        workspace.resize(1120, 760);
        workspace.show();

        SanctuaryFeed community("bulletin");
        community.setEntries({QJsonObject{{"id", "11111111-1111-4111-8111-111111111111"}, {"title", "A bulletin"}, {"body", "Body"}}});
        auto* title = community.findChild<QLabel*>("postTitle");
        QVERIFY(title);
        QVERIFY(title->text().contains("⌄"));
        SanctuaryFeed news("news");
        auto* browser = news.findChild<QTextBrowser*>("feedContent-news");
        QVERIFY(browser);
        const auto lightPixel = workspace.grab().toImage().pixelColor(5, 5);
        QVERIFY(lightPixel.lightness() > 220);

        auto dark = original;
        dark.setColor(QPalette::Window, QColor("#24272b"));
        dark.setColor(QPalette::WindowText, Qt::white);
        QApplication::setPalette(dark);
        QTRY_VERIFY(workspace.grab().toImage().pixelColor(5, 5).lightness() < 60);
        QVERIFY(home->styleSheet().contains("#1c2026"));
        QVERIFY(title->text().contains("#ebeff4"));
        QVERIFY(title->text().contains("⌄"));
        QVERIFY(browser->document()->defaultStyleSheet().contains("#91c6ff"));

        const auto capture = qEnvironmentVariable("SANCTUARY_CAPTURE_DIR");
        if (!capture.isEmpty()) QVERIFY(workspace.grab().save(capture + "/launcher-theme-dark.png"));

        QApplication::setPalette(light);
        QTRY_VERIFY(workspace.grab().toImage().pixelColor(5, 5).lightness() > 220);
        QVERIFY(home->styleSheet().contains("#ffffff"));
        QVERIFY(title->text().contains("#1f2328"));
    }

    void localJourneyWithoutAccountsOrNetwork()
    {
        SanctuaryHome home;
        home.setLocalMode(true);
        home.resize(1280, 800);
        home.show();
        QSignalSpy realPlay(&home, &SanctuaryHome::playRequested);
        QSignalSpy realInstall(&home, &SanctuaryHome::installRequested);
        QSignalSpy accounts(&home, &SanctuaryHome::accountsRequested);
        QSignalSpy links(&home, &SanctuaryHome::linkRequested);
        QSignalSpy persistence(&home, &SanctuaryHome::localStateChanged);
        QSignalSpy previewPlay(&home, &SanctuaryHome::localPlayRequested);
        QCOMPARE(home.activeStep(), 1);
        QTest::mouseClick(action(home,"discord"), Qt::LeftButton);
        QCOMPARE(home.activeStep(), 2);
        QTest::mouseClick(action(home,"microsoft"), Qt::LeftButton);
        QCOMPARE(home.activeStep(), 3);
        QCOMPARE(label(home,"heading")->text(), QString("Demander à rejoindre Sanctuary"));
        QTest::mouseClick(action(home,"access"), Qt::LeftButton);
        QVERIFY(label(home,"heading")->text().contains("En attente"));
        QVERIFY(action(home,"install")->isEnabled());
        QVERIFY(!action(home,"play")->isEnabled());
        QVERIFY(action(home,"codeToggle")->isHidden());
        QTest::mouseClick(action(home,"install"), Qt::LeftButton);
        QVERIFY(!action(home,"install")->isEnabled());
        QVERIFY(!home.findChild<QProgressBar*>("installationProgress")->isHidden());
        QTRY_VERIFY_WITH_TIMEOUT(home.localState().value("installed").toBool(), 6000);
        QVERIFY(!action(home,"play")->isEnabled());
        home.setLocalScenario("accepted");
        QVERIFY(home.localState().value("installed").toBool());
        QCOMPARE(home.activeStep(), 5);
        QVERIFY(action(home,"play")->isEnabled());
        QVERIFY(label(home,"codeValue")->isHidden() || !label(home,"codeValue")->isVisible());
        QTest::mouseClick(action(home,"play"), Qt::LeftButton);
        QCOMPARE(previewPlay.count(), 1);
        QCOMPARE(realPlay.count(), 0);
        QCOMPARE(realInstall.count(), 0);
        QCOMPARE(accounts.count(), 0);
        QCOMPARE(links.count(), 0);
        QVERIFY(persistence.count() >= 5);
    }
    void codeIsOptionalAndNeverBecomesAnAdmissionRequirement()
    {
        SanctuaryHome home;
        home.setLocalMode(true);
        home.setLocalScenario("ready");
        home.show();
        QApplication::processEvents();
        QVERIFY(action(home,"play")->isEnabled());
        QVERIFY(!label(home,"codeValue")->isVisible());
        const auto before = home.localState();
        QApplication::processEvents();
        QTest::mouseClick(action(home,"readyCodeToggle"), Qt::LeftButton);
        QCOMPARE(home.activeStep(), 4);
        QVERIFY(label(home,"readyCodeValue")->isVisible());
        QCOMPARE(label(home,"readyCodeValue")->font().family(), QString("Sga"));
        QVERIFY(action(home,"play")->isEnabled());
        QCOMPARE(home.localState(), before);
        QTest::mouseClick(action(home,"readyCodeToggle"), Qt::LeftButton);
        QCOMPARE(home.activeStep(), 5);
        QVERIFY(action(home,"play")->isEnabled());
        QCOMPARE(home.localState(), before);
    }
    void blockedAdmissionNeverAllowsPlayEvenWithPreparedGame()
    {
        SanctuaryHome home;
        home.setLocalMode(true);
        home.show();
        for (const auto& scenario : {"pending-ready", "sync", "rejected", "revoked"}) {
            home.setLocalScenario(scenario);
            QVERIFY(home.localState().value("installed").toBool());
            QCOMPARE(home.activeStep(), 3);
            QVERIFY(!action(home,"play")->isEnabled());
            QVERIFY(action(home,"advanced")->isEnabled());
            QVERIFY(action(home,"settings")->isEnabled());
            QVERIFY(action(home,"codeToggle")->isHidden());
        }
    }
    void scenarioChooserWorksThroughNativeButtons()
    {
        SanctuaryHome home;
        home.setLocalMode(true);
        home.show();
        auto* choice = home.findChild<QComboBox*>("scenarios");
        QVERIFY(choice);
        choice->setCurrentIndex(choice->findData("pending-ready"));
        QCOMPARE(home.activeStep(), 3);
        QVERIFY(home.localState().value("installed").toBool());
        QVERIFY(!action(home,"play")->isEnabled());
    }
    void localProgressRestoresButCannotLeakIntoNormalMode()
    {
        SanctuaryHome home;
        home.setLocalMode(true);
        home.setLocalScenario("ready");
        const auto saved = home.localState();
        SanctuaryHome restored;
        restored.setLocalMode(true, saved);
        QCOMPARE(restored.localState(), saved);
        QVERIFY(action(restored,"play")->isEnabled());
        restored.setLocalMode(false, saved);
        restored.setState(true, true, true);
        restored.setLocalScenario("ready"); // scenario controls are inert outside preview
        QVERIFY(!action(restored,"play")->isEnabled());
        QVERIFY(label(restored,"historicalBadge")->isHidden());
        QVERIFY(label(restored,"previewNotice")->parentWidget()->isHidden());
        QVERIFY(action(restored,"codeToggle")->isHidden());
        QVERIFY(!restored.localState().value("discord").toBool());
    }
    void corruptOrOutdatedPreviewStateDoesNotInventAccess()
    {
        SanctuaryHome home;
        home.setLocalMode(true, {{"version",1},{"discord",false},{"microsoft",false},{"access",3},{"installed",true}});
        QCOMPARE(home.activeStep(), 1);
        QCOMPARE(home.localState().value("access").toInt(), 0);
        QVERIFY(!action(home,"play")->isEnabled());
        home.setLocalMode(true, {{"version",17},{"discord",true},{"microsoft",true},{"access",3},{"installed",true}});
        QCOMPARE(home.activeStep(), 1);
        QVERIFY(!action(home,"play")->isEnabled());
    }
    void nativeToolsAndPublicLinksRemainUsableAfterLanguageChange()
    {
        SanctuaryHome home;
        home.setLocalMode(true);
        home.setLocalScenario("pending-ready");
        home.setState(false, false, false);
        home.show();
        QSignalSpy tools(&home, &SanctuaryHome::advancedRequested);
        QSignalSpy pages(&home, &SanctuaryHome::instanceToolRequested);
        QSignalSpy settings(&home, &SanctuaryHome::settingsRequested);
        QSignalSpy links(&home, &SanctuaryHome::linkRequested);
        QTest::mouseClick(action(home,"advanced"), Qt::LeftButton);
        QTest::mouseClick(action(home,"mods"), Qt::LeftButton);
        QTest::mouseClick(action(home,"shaders"), Qt::LeftButton);
        QTest::mouseClick(action(home,"instanceSettings"), Qt::LeftButton);
        QTest::mouseClick(action(home,"settings"), Qt::LeftButton);
        QTest::mouseClick(action(home,"news"), Qt::LeftButton);
        QTest::mouseClick(action(home,"site"), Qt::LeftButton);
        QCOMPARE(tools.count(), 1);
        QCOMPARE(pages.count(), 4);
        QCOMPARE(pages[0][0].toString(), QString("mods"));
        QCOMPARE(pages[1][0].toString(), QString("shaderpacks"));
        QCOMPARE(pages[2][0].toString(), QString("settings"));
        QCOMPARE(settings.count(), 1);
        QCOMPARE(pages[3][0].toString(), QString("news"));
        QCOMPARE(links[0][0].toUrl(), QUrl("https://sanctuary-minecraft.net/"));
        QVERIFY(label(home,"heading")->text().contains("Pending"));
    }
    void normalImportRemainsSeparateFromSimulatedInstallation()
    {
        SanctuaryHome home;
        QSignalSpy installs(&home, &SanctuaryHome::installRequested);
        QSignalSpy play(&home, &SanctuaryHome::playRequested);
        home.show();
        QVERIFY(!action(home,"microsoft")->isEnabled());
        QTest::mouseClick(action(home,"install"), Qt::LeftButton);
        QCOMPARE(installs.count(), 1);
        QCOMPARE(play.count(), 0);
        QVERIFY(!action(home,"play")->isEnabled());
        QVERIFY(label(home,"serverStatus")->text().contains("non vérifié"));
    }
    void realPackCannotBeReplacedBySimulatedInstallationState()
    {
        SanctuaryHome home;
        home.setLocalMode(true);
        home.setLocalScenario("ready");
        home.setPackState(false, false, {}, "Pack officiel à télécharger");
        home.show();
        QSignalSpy install(&home, &SanctuaryHome::installRequested);
        QVERIFY(!action(home,"play")->isEnabled());
        QTest::mouseClick(action(home,"install"), Qt::LeftButton);
        QCOMPARE(install.count(), 1);
        home.setPackState(true, false, "beta.373", "Pack vérifié");
        QVERIFY(action(home,"play")->isEnabled());
        home.setPackState(false, true, "beta.373", "Synchronisation");
        QVERIFY(!action(home,"play")->isEnabled());
        QVERIFY(home.findChild<QLabel*>("packHeading")->text() == "Sanctuary Beta");
        QVERIFY(home.findChild<QWidget*>("inlineAccounts")->isVisible());
    }
    void layoutAndRenderedStatesInBothLanguages()
    {
        const auto capture = qEnvironmentVariable("SANCTUARY_CAPTURE_DIR");
        if (!capture.isEmpty()) QVERIFY(QDir().mkpath(capture));
        for (bool french : {true, false}) {
            QMainWindow window;
            auto* workspace = new SanctuaryWorkspace(&window);
            window.setCentralWidget(workspace);
            auto* home = new SanctuaryHome(nullptr, SanctuaryHome::View::Setup);
            home->setEmbedded(true);
            home->setLocalMode(true);
            home->setState(false, false, french);
            home->setPackState(true, false, "beta.373", french ? "Pack vérifié" : "Verified pack");
            workspace->setPages({home});
            workspace->setFrench(french);
            for (const QSize size : {QSize(1000, 680), QSize(1120, 760), QSize(1280, 800)}) {
                window.resize(size);
                window.show();
                int footerBottom = -1;
                for (const auto& scenario : {"start", "microsoft", "apply", "pending", "pending-ready", "sync", "accepted", "ready", "rejected", "revoked"}) {
                    home->setLocalScenario(scenario);
                    QApplication::processEvents();
                    if (window.size() != size) {
                        qInfo() << french << size << scenario << "minimum" << home->minimumSizeHint();
                        if (!capture.isEmpty()) window.grab().save(capture + "/overflow.png");
                    }
                    QCOMPARE(window.size(), size); // The page must not grow beyond the supported window.
                    for (auto* scroll : home->findChildren<QAbstractScrollArea*>())
                        QVERIFY(!scroll->isVisible()); // The scenario combo's closed popup may own a list view.
                    auto* header = home->findChild<QWidget*>("homeHeader");
                    auto* body = home->findChild<QWidget*>("homeBody");
                    auto* footer = home->findChild<QWidget*>("footer");
                    auto* play = action(*home,"play");
                    auto* modes = action(*home,"playModes");
                    auto* wordmark = workspace->findChild<QLabel*>("workspaceWordmark");
                    QVERIFY(wordmark);
                    QCOMPARE(header->mapTo(workspace, QPoint()).y(), wordmark->mapTo(workspace, QPoint()).y());
                    QVERIFY(header->mapTo(workspace, QPoint()).x() > wordmark->geometry().right());
                    QVERIFY(header->geometry().bottom() < body->geometry().top());
                    QVERIFY(body->geometry().bottom() < footer->geometry().top());
                    QCOMPARE(play->parentWidget(), footer);
                    QCOMPARE(play->geometry().right() + 1, modes->geometry().left());
                    QVERIFY(modes->geometry().right() >= footer->width() - 2);
                    QVERIFY(play->geometry().bottom() >= footer->height() - 2);
                    const int bottom = footer->mapTo(home, footer->rect().bottomRight()).y();
                    if (footerBottom >= 0) QCOMPARE(bottom, footerBottom);
                    footerBottom = bottom;
                    QVERIFY(home->rect().contains(footer->mapTo(home, footer->rect().bottomRight())));
                    if (home->findChild<QWidget*>("inlineAccounts")->isVisible()) {
                        auto* steps = home->findChild<QWidget*>("steps");
                        QVERIFY(body->rect().contains(steps->mapTo(body, steps->rect().bottomRight())));
                    } else {
                        const auto intendance = home->findChild<QWidget*>("communityCard-bulletin")->geometry();
                        const auto gazette = home->findChild<QWidget*>("communityCard-article")->geometry();
                        const auto board = home->findChild<QWidget*>("communityCard-notice")->geometry();
                        QVERIFY(intendance.bottom() < gazette.top());
                        QCOMPARE(gazette.top(), board.top());
                        QVERIFY(gazette.right() < board.left());
                        QCOMPARE(intendance.left(), gazette.left());
                        QCOMPARE(intendance.right(), board.right());
                    }
                    auto* toggle = home->communityUnlocked() ? action(*home,"readyCodeToggle") : action(*home,"codeToggle");
                    if (toggle->isVisible()) {
                        QTest::mouseClick(toggle, Qt::LeftButton);
                        QApplication::processEvents();
                        QCOMPARE(window.size(), size);
                        QVERIFY(body->geometry().bottom() < footer->geometry().top());
                        QCOMPARE(footer->mapTo(home, footer->rect().bottomRight()).y(), footerBottom);
                        if (home->findChild<QWidget*>("inlineAccounts")->isVisible()) {
                            auto* steps = home->findChild<QWidget*>("steps");
                            QVERIFY(body->rect().contains(steps->mapTo(body, steps->rect().bottomRight())));
                        }
                        QTest::mouseClick(toggle, Qt::LeftButton);
                    }
                    if (!capture.isEmpty() && size == QSize(1120, 760) && QStringList{"start","pending","ready"}.contains(scenario))
                        QVERIFY(window.grab().save(capture + "/" + scenario + (french ? "-fr.png" : "-en.png")));
                }
            }
        }
    }
    void setupRemainsAvailableAfterDiscordWhileHomeOnlyShowsPosts()
    {
        QMainWindow window;
        auto* workspace = new SanctuaryWorkspace(&window);
        window.setCentralWidget(workspace);
        auto* home = new SanctuaryHome(nullptr,SanctuaryHome::View::Dashboard);
        auto* setup = new SanctuaryHome(nullptr,SanctuaryHome::View::Setup);
        auto* news = new SanctuaryNewsPage;
        workspace->setPages({setup,home,news});
        QVERIFY(workspace->selectPage("home"));
        const QJsonObject profile{{"version",1},{"user",QJsonObject{{"display_name","Example player"}}},{"access",QJsonObject{{"status","granted"}}}};
        for (auto* page : {home,setup}) {
            page->setEmbedded(true);
            page->setPackState(true,false,"beta.373","Pack vérifié");
            page->setDiscordState(true,false,profile,"Discord connecté");
        }
        window.resize(1000,680);
        window.show();
        QApplication::processEvents();
        QVERIFY(home->communityUnlocked());
        QVERIFY(home->findChild<QWidget*>("homeHeader")->isVisible());
        QCOMPARE(home->findChild<QLabel*>("heading")->text(),QString("Jouer"));
        QVERIFY(QRegularExpression("[0-9]{4} · [0-9]{2}:[0-9]{2}$").match(home->findChild<QLabel*>("subtitle")->text()).hasMatch());
        QVERIFY(home->findChild<QLabel*>("eyebrow")->isHidden());
        QVERIFY(home->findChild<QLabel*>("subtitle")->isVisible());
        QVERIFY(home->findChild<QWidget*>("inlineAccounts")->isHidden());
        QCOMPARE(home->findChildren<QLabel*>(QRegularExpression("communityTitle-.*")).size(),3);
        home->setState(true,false,false);
        QCOMPARE(home->findChild<QLabel*>("communityTitle-notice")->text(),QString("Notice board"));
        home->setState(true,false,true);
        QCOMPARE(home->findChild<QLabel*>("communityTitle-notice")->text(),QString("Tableau d’affichage"));
        QVERIFY(workspace->selectPage("setup"));
        QApplication::processEvents();
        QVERIFY(setup->findChild<QWidget*>("inlineAccounts")->isVisible());
        QVERIFY(setup->findChild<QWidget*>("communityHome")->isHidden());
        QCOMPARE(setup->activeStep(),2);
        QVERIFY(!action(*setup,"microsoft")->isEnabled());
        QVERIFY(!action(*setup,"play")->isEnabled());
        QVERIFY(workspace->selectPage("home"));
        QSignalSpy navigation(home,&SanctuaryHome::instanceToolRequested);
        QTest::mouseClick(home->findChild<QPushButton*>("setupToggle"),Qt::LeftButton);
        QCOMPARE(navigation.count(),1);
        QCOMPARE(navigation[0][0].toString(),QString("setup"));
        const QJsonObject post{{"id","11111111-1111-4111-8111-111111111111"},{"author_name","Notch"},
            {"title","Publication de test"},{"body","Texte de test du rendu Qt, sans données privées. Les titres déplient la publication dans le launcher."}};
        for (auto* feed : home->findChildren<SanctuaryFeed*>()) {
            feed->setEntries({post});
            if (feed->findChild<QWidget*>("postDetails")->isHidden())
                QMetaObject::invokeMethod(feed->findChild<QLabel*>("postTitle"),"linkActivated",Q_ARG(QString,"toggle"));
        }
        for (const QSize size : {QSize(1000,680),QSize(1120,760),QSize(1280,800),QSize(1600,900)}) {
            window.resize(size);
            QVERIFY(workspace->selectPage("news"));
            QApplication::processEvents();
            const auto nativeTitle = workspace->findChild<QLabel*>("workspaceTitle")->mapTo(workspace,QPoint());
            const auto nativeRight = news->mapTo(workspace,news->rect().topRight()).x();
            for (auto* page : {setup,home}) {
                QVERIFY(workspace->selectPage(page->id()));
                QApplication::processEvents();
                auto* header = page->findChild<QWidget*>("homeHeader");
                auto* footer = page->findChild<QWidget*>("footer");
                QCOMPARE(header->mapTo(workspace,QPoint()),nativeTitle);
                QCOMPARE(header->mapTo(workspace,header->rect().topRight()).x(),nativeRight);
                QCOMPARE(footer->mapTo(workspace,QPoint()).x(),nativeTitle.x());
                QCOMPARE(footer->mapTo(workspace,footer->rect().topRight()).x(),nativeRight);
            }
            QCOMPARE(window.size(),size);
            auto* footer = home->findChild<QWidget*>("footer");
            QVERIFY(home->rect().contains(footer->mapTo(home,footer->rect().bottomRight())));
            const auto capture=qEnvironmentVariable("SANCTUARY_CAPTURE_DIR");
            if (!capture.isEmpty() && size==QSize(1120,760)) QVERIFY(window.grab().save(capture+"/minimal-home-fr.png"));
        }
        QVERIFY(workspace->selectPage("setup"));
        window.resize(1120,760);
        QApplication::processEvents();
        const auto capture=qEnvironmentVariable("SANCTUARY_CAPTURE_DIR");
        if (!capture.isEmpty()) QVERIFY(window.grab().save(capture+"/getting-started-fr.png"));
    }
    void sidebarConnectionRunsEachRequiredStepOnThePlayPage()
    {
        SanctuaryWorkspace workspace;
        auto* playPage = new SanctuaryHome(nullptr, SanctuaryHome::View::Dashboard);
        playPage->setEmbedded(true);
        workspace.setPages({playPage, new SanctuaryNewsPage});
        auto* connection = playPage->createConnectionButton();
        workspace.setConnectionButton(connection);
        workspace.setPlayReady(playPage->setupComplete());
        connect(playPage, &SanctuaryHome::setupCompletionChanged, &workspace, &SanctuaryWorkspace::setPlayReady);
        auto* playNav = workspace.findChild<QPushButton*>("nav-home");
        playPage->setState(false, true, true);
        playPage->setDiscordState(false, false, {}, {});
        playPage->setMicrosoftSignInState(SanctuaryHome::MicrosoftSignIn::Distribution, false);
        workspace.resize(1120, 760);
        workspace.show();

        QCOMPARE(workspace.selectedPage(), static_cast<BasePage*>(playPage));
        QVERIFY(!workspace.getPage("setup"));
        QVERIFY(!connection->isCheckable());
        QCOMPARE(connection->property("progress").toString(), QString("start"));
        QCOMPARE(connection->text(), QString("Connecter Discord"));
        QVERIFY(!connection->icon().pixmap(connection->iconSize()).isNull());
        QCOMPARE(playNav->property("playReady"), QVariant(false));
        QVERIFY(playNav->isEnabled());
        QVERIFY(!action(*playPage, "play")->isEnabled());
        QVERIFY(connection->toolTip().contains("navigateur"));
        QVERIFY(action(*playPage, "startSetup")->isHidden());
        QVERIFY(action(*playPage, "setupToggle")->isHidden());
        const auto capture = qEnvironmentVariable("SANCTUARY_CAPTURE_DIR");
        if (!capture.isEmpty()) QVERIFY(workspace.grab().save(capture + "/sidebar-connection.png"));

        QSignalSpy discord(playPage, &SanctuaryHome::discordRequested);
        connection->click();
        QCOMPARE(discord.count(), 1);
        QJsonObject profile{{"version", 1}, {"user", QJsonObject{{"display_name", "Example player"}}},
                            {"access", QJsonObject{{"status", "pending"}}}};
        playPage->setDiscordState(true, false, profile, {});
        QCOMPARE(connection->text(), QString("Connecter Microsoft"));
        QCOMPARE(connection->property("progress").toString(), QString("partial"));
        QSignalSpy microsoft(playPage, &SanctuaryHome::microsoftSignInRequested);
        connection->click();
        QCOMPARE(microsoft.count(), 1);
        playPage->setMicrosoftSignInState(SanctuaryHome::MicrosoftSignIn::Distribution, true, "ExamplePlayer");
        QCOMPARE(connection->text(), QString("Actualiser mon accès"));
        QVERIFY(connection->toolTip().contains("en cours d'examen"));
        QSignalSpy refresh(playPage, &SanctuaryHome::discordRefreshRequested);
        connection->click();
        QCOMPARE(refresh.count(), 1);

        profile["access"] = QJsonObject{{"status", "granted"}};
        playPage->setDiscordState(true, false, profile, {});
        playPage->setPackState(false, false, {}, {});
        QCOMPARE(connection->text(), QString("Installer Sanctuary"));
        QVERIFY(action(*playPage, "install")->isHidden());
        QSignalSpy install(playPage, &SanctuaryHome::installRequested);
        connection->click();
        QCOMPARE(install.count(), 1);
        playPage->setPackState(true, false, "beta.387", {});
        playPage->setState(true, true, true);
        QCOMPARE(connection->text(), QString("tout est bon ?"));
        QVERIFY(connection->icon().isNull());
        QCOMPARE(connection->property("progress").toString(), QString("complete"));
        QVERIFY(connection->menu());
        QCOMPARE(playNav->property("playReady"), QVariant(true));
        QVERIFY(action(*playPage, "play")->isEnabled());
        QCOMPARE(workspace.selectedPage(), static_cast<BasePage*>(playPage));
        if (!capture.isEmpty()) QVERIFY(workspace.grab().save(capture + "/sidebar-connected.png"));

        playPage->setPackState(true, false, "beta.387", {}, -1, "beta.394");
        QCOMPARE(connection->text(), QString("Mise à jour disponible"));
        QCOMPARE(connection->property("progress").toString(), QString("update"));
        QVERIFY(connection->toolTip().contains("beta.394"));
        QVERIFY(connection->icon().isNull());
        QVERIFY(!connection->menu());
        QCOMPARE(install.count(), 1);
        playPage->setGameBusy(true);
        QVERIFY(!connection->isEnabled());
        QVERIFY(connection->toolTip().contains("Fermez le jeu"));
        playPage->setGameBusy(false);
        QVERIFY(connection->isEnabled());
        connection->click();
        QCOMPARE(install.count(), 2);
        playPage->setPackState(true, false, "beta.394", {});
        QCOMPARE(connection->property("progress").toString(), QString("complete"));
        QVERIFY(connection->menu());

        playPage->setState(true, true, false);
        workspace.setFrench(false);
        QCOMPARE(connection->text(), QString("All set?"));
        QTRY_COMPARE_WITH_TIMEOUT(connection->text(), QString("You're connected!"), 5000);
        QCOMPARE(workspace.findChild<QPushButton*>("nav-home")->text(), QString("Play"));
        playPage->setState(true, true, true);
        QCOMPARE(connection->text(), QString("Vous êtes connecté !"));
        playPage->setState(true, true, false);
        playPage->setDiscordState(false, false, {}, {});
        QCOMPARE(connection->text(), QString("Connect Discord"));
        QCOMPARE(connection->property("progress").toString(), QString("partial"));
        QVERIFY(!connection->icon().pixmap(connection->iconSize()).isNull());
        QCOMPARE(playNav->property("playReady"), QVariant(false));
        QVERIFY(!action(*playPage, "play")->isEnabled());
        QVERIFY(!playPage->canPlayMinecraft());
        QVERIFY(!connection->menu());
    }
    void microsoftDevelopmentTestRequestsRealAuthWithoutInventingAdmission()
    {
        SanctuaryHome setup(nullptr,SanctuaryHome::View::Setup);
        setup.setJoinOnPlay(true);
        setup.setEmbedded(true);
        setup.setState(true,true,true);
        setup.setPackState(true,false,"beta.373","Pack verified");
        const QJsonObject profile{{"version",1},{"user",QJsonObject{{"display_name","Test player"}}},{"access",QJsonObject{{"status","granted"}}}};
        setup.setDiscordState(true,false,profile,"Discord connected");
        setup.setMicrosoftSignInState(SanctuaryHome::MicrosoftSignIn::Development, false);
        setup.resize(1000,680);
        setup.show();
        QSignalSpy login(&setup, &SanctuaryHome::microsoftSignInRequested);
        QSignalSpy local(&setup,&SanctuaryHome::localStateChanged);
        QVERIFY(action(setup,"microsoft")->isEnabled());
        QTest::mouseClick(action(setup,"microsoft"),Qt::LeftButton);
        QCOMPARE(login.count(),1);
        QCOMPARE(local.count(),0);
        QCOMPARE(setup.activeStep(),2);
        setup.setMicrosoftSignInState(SanctuaryHome::MicrosoftSignIn::Development, false, {}, "Microsoft validated; Minecraft not confirmed.\nService error");
        QCOMPARE(setup.activeStep(),2);
        QVERIFY(!action(setup,"play")->isEnabled());
        setup.setMicrosoftSignInState(SanctuaryHome::MicrosoftSignIn::Development, true, "TestPlayer");
        QCOMPARE(setup.activeStep(),5);
        QCOMPARE(label(setup,"detail2")->text(),QString("TestPlayer"));
        QVERIFY(!action(setup,"play")->isEnabled());
        QCOMPARE(action(setup,"microsoft")->text(),QString("Changer de compte"));
        QTest::mouseClick(action(setup,"microsoft"),Qt::LeftButton);
        QCOMPARE(login.count(),2);
        setup.setMicrosoftSignInState(SanctuaryHome::MicrosoftSignIn::Unavailable, false);
        QVERIFY(!action(setup,"microsoft")->isEnabled());
    }
    void playDefaultsToMinecraftAndTheMenuCanSelectSanctuary()
    {
        SanctuaryHome home;
        home.setState(true, true, true);
        home.setPackState(true, false, "beta.381", "Verified");
        home.setMicrosoftSignInState(SanctuaryHome::MicrosoftSignIn::Distribution, true, "Tester");
        QSignalSpy launch(&home, &SanctuaryHome::playRequested);
        QSignalSpy mode(&home, &SanctuaryHome::playModeChanged);
        auto* play = action(home, "play");
        auto* menu = action(home, "playModes")->menu();
        QCOMPARE(play->text(), QString("Jouer"));
        QVERIFY(play->isEnabled());
        play->click();
        QCOMPARE(launch.count(), 1);
        QCOMPARE(launch.takeFirst().at(0).toBool(), false);

        menu->actions().at(1)->trigger();
        QCOMPARE(mode.takeFirst().at(0).toBool(), true);
        QCOMPARE(play->text(), QString("Rejoindre Sanctuary"));
        QVERIFY(!play->isEnabled());
        home.setDiscordState(true, false, QJsonObject{
            {"version", 1},
            {"user", QJsonObject{{"display_name", "Tester"}, {"minecraft_username", "tester"}}},
            {"access", QJsonObject{{"status", "granted"}}},
        }, QString());
        QVERIFY(play->isEnabled());
        play->click();
        QCOMPARE(launch.count(), 1);
        QCOMPARE(launch.takeFirst().at(0).toBool(), true);
        menu->actions().at(0)->trigger();
        QCOMPARE(play->text(), QString("Jouer"));
    }
    void distributionExposesMicrosoftSignInWithoutDevelopmentMode()
    {
        SanctuaryHome setup(nullptr, SanctuaryHome::View::Setup);
        setup.setState(false, true, true);
        setup.setDiscordState(false, false, {}, {});
        setup.setMicrosoftSignInState(SanctuaryHome::MicrosoftSignIn::Distribution, false);
        setup.show();
        auto* button = action(setup, "microsoft");
        QCOMPARE(button->text(), QString("Connecter Microsoft"));
        QVERIFY(button->isEnabled());
        QSignalSpy login(&setup, &SanctuaryHome::microsoftSignInRequested);
        QTest::mouseClick(button, Qt::LeftButton);
        QCOMPARE(login.count(), 1);
        QVERIFY(!setup.canLaunchGame());
    }
    void onlinePlayRequiresTheAdmittedMinecraftAccountAndAnIdleVerifiedPack()
    {
        SanctuaryHome home(nullptr,SanctuaryHome::View::Setup);
        home.setJoinOnPlay(true);
        home.setState(true,true,true);
        home.setLocalMode(true);
        home.setLocalScenario("ready");
        home.setPackState(true,false,"beta.373","Pack verified");
        QJsonObject profile{{"version",1},{"user",QJsonObject{{"display_name","Test player"},{"minecraft_username","TestPlayer"}}},
            {"access",QJsonObject{{"status","granted"}}}};
        home.setDiscordState(true,false,profile,"Connected");
        home.setMicrosoftSignInState(SanctuaryHome::MicrosoftSignIn::Distribution, false);
        home.show();
        QSignalSpy real(&home,&SanctuaryHome::playRequested);
        QSignalSpy local(&home,&SanctuaryHome::localPlayRequested);
        auto blocked = [&] {
            QVERIFY(!home.canLaunchGame());
            QVERIFY(!action(home,"play")->isEnabled());
            QVERIFY(QMetaObject::invokeMethod(action(home,"play"),"clicked"));
            QCOMPARE(real.count(),0);
            QCOMPARE(local.count(),0);
        };
        blocked();
        home.setMicrosoftSignInState(SanctuaryHome::MicrosoftSignIn::Distribution, true, "OtherPlayer");
        blocked();
        home.setMicrosoftSignInState(SanctuaryHome::MicrosoftSignIn::Distribution, true, "testplayer"); // Minecraft names are case insensitive.
        QVERIFY(home.canLaunchGame());
        QVERIFY(action(home,"play")->isEnabled());
        home.setGameBusy(false, true);
        blocked();
        QCOMPARE(action(home,"play")->text(), QString("Envoi du skin…"));
        home.setGameBusy(false);
        QVERIFY(home.canLaunchGame());
        home.setGameBusy(true);
        blocked();
        QVERIFY(!action(home,"install")->isEnabled());
        home.setGameBusy(false);
        QVERIFY(action(home,"install")->isEnabled());
        home.setPackState(false,false,"beta.373","Changed file");
        blocked();
        home.setPackState(true,true,"beta.373","Synchronizing");
        blocked();
        home.setPackState(true,false,"beta.373","Verified");
        for (const auto& status : {"pending","synchronizing","revoked","rejected","guild_required"}) {
            auto denied = profile;
            denied["access"] = QJsonObject{{"status",status}};
            home.setDiscordState(true,false,denied,"Waiting");
            blocked();
        }
        home.setDiscordState(true,true,profile,"Refreshing");
        blocked();
        home.setDiscordState(false,false,{},"Disconnected");
        blocked();
        home.setDiscordState(true,false,profile,"Connected");
        home.setState(false,true,true);
        blocked();
        home.setState(true,true,false);
        QVERIFY(home.canLaunchGame());
        QTest::mouseClick(action(home,"play"),Qt::LeftButton);
        QCOMPARE(real.count(),1);
        QCOMPARE(local.count(),0);
        QVERIFY(!label(home,"readyCodeValue")->isVisible()); // No code entry required.
    }
    void realDiscordAccessCannotBeReplacedByLocalScenarios()
    {
        SanctuaryHome home;
        home.setEmbedded(true);
        home.setLocalMode(true);
        home.setLocalScenario("ready");
        home.setPackState(true, false, "beta.373", "Pack vérifié");
        home.setDiscordState(false, false, {}, "Connecter Discord");
        home.show();
        QSignalSpy login(&home, &SanctuaryHome::discordRequested);
        QSignalSpy previewPlay(&home, &SanctuaryHome::localPlayRequested);
        QSignalSpy links(&home, &SanctuaryHome::linkRequested);
        QTest::mouseClick(action(home,"discord"), Qt::LeftButton);
        QCOMPARE(login.count(), 1);
        QVERIFY(!home.communityUnlocked());
        QVERIFY(!action(home,"play")->isEnabled());
        QJsonObject profile{{"version",1},{"user",QJsonObject{{"display_name","Real Discord profile"}}},{"access",QJsonObject{{"status","granted"}}}};
        home.setDiscordState(true, false, profile, "Discord connecté");
        QVERIFY(home.communityUnlocked());
        QVERIFY(home.findChild<QWidget*>("communityHome")->isVisible());
        QVERIFY(!action(home,"play")->isEnabled());
        QVERIFY(!action(home,"microsoft")->isEnabled());
        QTest::mouseClick(action(home,"readyCodeToggle"), Qt::LeftButton);
        QCOMPARE(links.count(),1);
        QCOMPARE(links[0][0].toUrl(),QUrl("https://sanctuary-minecraft.net/candidature"));
        QVERIFY(!label(home,"readyCodeValue")->isVisible());
        home.setLocalScenario("ready");
        QVERIFY(!action(home,"play")->isEnabled());
        QCOMPARE(previewPlay.count(),0);
        profile["access"] = QJsonObject{{"status","revoked"}};
        home.setDiscordState(true,false,profile,"Accès retiré");
        QVERIFY(!home.communityUnlocked());
        home.setDiscordState(true,false,{},"Lecture impossible");
        QVERIFY(!home.communityUnlocked());
        home.setDiscordState(false,false,{},"Déconnecté");
        QCOMPARE(home.activeStep(),1);
        QVERIFY(home.findChild<QWidget*>("communityHome")->isHidden());
    }
    void homeSwitchesFromStepsToCommunityWithoutRequiringTheCode()
    {
        SanctuaryHome home;
        home.setLocalMode(true);
        home.setEmbedded(true);
        home.setPackState(false, false, {}, "Pack à installer");
        home.show();
        QVERIFY(home.findChild<QWidget*>("inlineAccounts")->isVisible());
        QVERIFY(home.findChild<QWidget*>("communityHome")->isHidden());
        home.setLocalScenario("ready");
        QVERIFY(!home.communityUnlocked());
        home.setPackState(true, false, "beta.373", "Pack vérifié");
        QVERIFY(home.communityUnlocked());
        QVERIFY(home.findChild<QWidget*>("inlineAccounts")->isHidden());
        QVERIFY(home.findChild<QWidget*>("communityHome")->isVisible());
        QVERIFY(!label(home,"readyCodeValue")->isVisible());
        home.setLocalScenario("pending-ready");
        QVERIFY(home.findChild<QWidget*>("communityHome")->isHidden());
        QVERIFY(home.findChild<QWidget*>("inlineAccounts")->isVisible());
    }
};
QTEST_MAIN(SanctuaryHomeTest)
#include "SanctuaryHome_test.moc"
