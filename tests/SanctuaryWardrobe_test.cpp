// SPDX-License-Identifier: GPL-3.0-only
#include <QBuffer>
#include <QApplication>
#include <QFile>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QPainter>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>
#include "minecraft/skins/SkinWardrobe.h"
#include "ui/SanctuaryWardrobePage.h"
#include "ui/SanctuaryWorkspace.h"
#include "ui/WardrobeScene.h"

namespace {
using Arms = SkinWardrobe::Arms;
using Status = SkinWardrobe::Status;
const QString First = "11111111222233334444555555555555";
const QString Other = "22222222333344445555666666666666";

QByteArray sample(QColor color, int height = 64, bool slim = false)
{
    QImage image(64, height, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.fillRect(0, 0, 32, 16, QColor("#613824"));
    p.fillRect(9, 11, 6, 5, QColor("#edba8a"));
    p.fillRect(10, 12, 1, 1, Qt::black);
    p.fillRect(13, 12, 1, 1, Qt::black);
    p.fillRect(0, 0, 32, 2, color.lighter());
    p.fillRect(0, 8, 32, 2, color);
    p.fillRect(0, 16, 16, 16, QColor("#263858"));
    p.fillRect(16, 16, 24, 16, color);
    p.fillRect(16, 27, 24, 2, QColor("#613824"));
    p.fillRect(23, 27, 2, 2, Qt::yellow);
    p.fillRect(40, 16, slim ? 14 : 16, 16, color.darker());
    p.fillRect(16, 48, 16, 16, QColor("#263858"));
    p.fillRect(32, 48, slim ? 14 : 16, 16, color.darker());
    p.end();
    QByteArray png;
    QBuffer out(&png);
    out.open(QIODevice::WriteOnly);
    image.save(&out, "PNG");
    return png;
}

QByteArray capePng()
{
    QImage cape(64, 32, QImage::Format_ARGB32);
    cape.fill(Qt::transparent);
    QPainter painter(&cape);
    painter.fillRect(0, 0, 22, 17, QColor("#37245c"));
    painter.fillRect(1, 1, 10, 16, QColor("#6442a5"));
    painter.fillRect(1, 15, 10, 1, QColor("#eaca7b"));
    painter.fillRect(5, 4, 2, 8, QColor("#eaca7b"));
    painter.fillRect(3, 7, 6, 2, QColor("#eaca7b"));
    painter.end();
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    cape.save(&buffer, "PNG");
    return bytes;
}

QString writeFile(const QTemporaryDir& dir, const QString& name, const QByteArray& data)
{
    QFile file(dir.filePath(name));
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()) return {};
    return file.fileName();
}

MinecraftAccountPtr player(const QString& id = First)
{
    auto account = MinecraftAccount::createBlankMSA();
    auto& data = *account->accountData();
    data.accountState = AccountState::Online;
    data.minecraftEntitlement.ownsMinecraft = true;
    data.minecraftProfile.id = id;
    data.minecraftProfile.name = "Demo";
    data.minecraftProfile.currentCape = "untouched";
    data.minecraftProfile.skin = {"old", "https://textures.minecraft.net/texture/old", "CLASSIC", sample(QColor("#367653"))};
    data.yggdrasilToken.token = "test-only";
    return account;
}

QByteArray confirmation(const QString& id = First, const QString& variant = "CLASSIC", const QString& texture = "new")
{
    QJsonObject skin{{"id", texture}, {"url", "https://textures.minecraft.net/texture/" + texture},
                     {"state", "ACTIVE"}, {"variant", variant}};
    return QJsonDocument(QJsonObject{{"id", id}, {"name", "Demo"}, {"skins", QJsonArray{skin}}}).toJson();
}

class Reply final : public QNetworkReply {
public:
    Reply(const QNetworkRequest& req, QObject* parent) : QNetworkReply(parent)
    {
        setRequest(req);
        setUrl(req.url());
        open(QIODevice::ReadOnly);
    }
    void complete(int code, QByteArray body)
    {
        m_body = std::move(body);
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, code);
        setFinished(true);
        emit readyRead();
        emit finished();
    }
    void abort() override { setError(OperationCanceledError, "aborted"); complete(0, {}); }
protected:
    qint64 readData(char* target, qint64 maximum) override
    {
        const auto size = qMin(maximum, qint64(m_body.size()));
        if (size <= 0) return -1;
        memcpy(target, m_body.constData(), size);
        m_body.remove(0, size);
        return size;
    }
private:
    QByteArray m_body;
};

class Network final : public QNetworkAccessManager {
public:
    Reply* reply = nullptr;
    QList<Operation> operations;
    QByteArray payload;
protected:
    QNetworkReply* createRequest(Operation op, const QNetworkRequest& request, QIODevice* body) override
    {
        operations.append(op);
        if (body) payload = body->readAll();
        reply = new Reply(request, this);
        return reply;
    }
};

class NeighborPage final : public QWidget, public BasePage {
public:
    explicit NeighborPage(const QString& key) : m_key(key) {}
    QString id() const override { return m_key; }
    QString displayName() const override { return m_key == "map" ? "Carte" : m_key == "wiki" ? "Wiki" : m_key; }
    QIcon icon() const override { return {}; }
private:
    QString m_key;
};
}

class SanctuaryWardrobeTest : public QObject {
    Q_OBJECT
private slots:
    void remembersPerProfileAndProtectsDamagedFiles()
    {
        QTemporaryDir dir;
        Network network;
        auto account = player();
        SkinWardrobe wardrobe(QDir(dir.path()), &network);
        wardrobe.setAccount(account);
        QCOMPARE(wardrobe.current(), 0);
        const auto initial = wardrobe.entries()[0].lastWorn;
        const auto path = writeFile(dir, "Marin.png", sample(Qt::blue, 64, true));
        QCOMPARE(wardrobe.importFile(path, Arms::Auto, false), 1);
        QCOMPARE(wardrobe.importFile(path, Arms::Slim, false), 1);
        QCOMPARE(wardrobe.importFile(path, Arms::Classic, false), 2);
        QCOMPARE(wardrobe.entries().size(), 3);
        QVERIFY(wardrobe.entries()[1].slim);
        QVERIFY(!wardrobe.entries()[2].slim);
        wardrobe.rename(1, "  Océan  ");
        wardrobe.setFavorite(1, true);
        QCOMPARE(wardrobe.history(), QList<int>{0});
        wardrobe.setAccount(player(Other));
        QCOMPARE(wardrobe.entries().size(), 1);
        QVERIFY(QFile::remove(path));
        wardrobe.setAccount(account);
        QCOMPARE(wardrobe.entries().size(), 3);
        QCOMPARE(wardrobe.entries()[0].lastWorn, initial);
        QCOMPARE(wardrobe.entries()[1].name, QString("Océan"));
        QVERIFY(wardrobe.entries()[1].favorite);
        QVERIFY(network.operations.isEmpty());
        QFile stored(dir.filePath(First + ".json"));
        QVERIFY(stored.open(QIODevice::ReadOnly));
        QVERIFY(!stored.readAll().contains("test-only"));
        stored.close();
        wardrobe.setAccount(nullptr);
        writeFile(dir, First + ".json", "broken");
        wardrobe.setAccount(account);
        QCOMPARE(wardrobe.status(), Status::ReadError);
        QVERIFY(!wardrobe.canWear());
        QVERIFY(stored.open(QIODevice::ReadOnly));
        QCOMPARE(stored.readAll(), QByteArray("broken"));
    }

    void rejectsInvalidFilesAndKeepsLegacyClassic()
    {
        QTemporaryDir dir;
        Network network;
        SkinWardrobe wardrobe(QDir(dir.path()), &network);
        wardrobe.setAccount(player());
        for (const auto& data : {QByteArray("not a PNG"), sample(Qt::red, 63), QByteArray(524289, 'x')}) {
            QCOMPARE(wardrobe.importFile(writeFile(dir, "bad.png", data), Arms::Auto, true), -1);
            QCOMPARE(wardrobe.status(), Status::InvalidImage);
        }
        QCOMPARE(wardrobe.importFile(writeFile(dir, "old.png", sample(Qt::red, 32)), Arms::Slim, false), 1);
        QVERIFY(!wardrobe.entries()[1].slim);
        QCOMPARE(wardrobe.entries()[1].texture.size(), QSize(64, 64));
        wardrobe.setPlaying(true);
        wardrobe.wear(1);
        QVERIFY(network.operations.isEmpty());
    }

    void observesExternalChangesButNeverOverwritesAnUnavailableSkin()
    {
        QTemporaryDir dir;
        Network network;
        auto account = player();
        SkinWardrobe wardrobe(QDir(dir.path()), &network);
        wardrobe.setAccount(account);
        auto& skin = account->accountData()->minecraftProfile.skin;
        skin.data = sample(Qt::yellow);
        wardrobe.setAccount(account);
        QCOMPARE(wardrobe.history(), QList<int>({1, 0}));
        skin.data.clear();
        wardrobe.setAccount(account);
        QCOMPARE(wardrobe.status(), Status::MissingSkin);
        wardrobe.wear(0);
        QVERIFY(network.operations.isEmpty());
        QCOMPARE(wardrobe.history(), QList<int>({1, 0}));
    }

    void directUploadIsSingleAndHistoryNeedsConfirmation()
    {
        QTemporaryDir dir;
        Network network;
        const auto account = player();
        SkinWardrobe wardrobe(QDir(dir.path()), &network);
        wardrobe.setAccount(account);
        auto path = writeFile(dir, "Marin.png", sample(Qt::blue, 64, true));
        QCOMPARE(wardrobe.importFile(path, Arms::Auto, true), 1);
        QVERIFY(wardrobe.busy());
        QCOMPARE(wardrobe.history(), QList<int>{0});
        wardrobe.wear(1);
        QCOMPARE(network.operations, QList<QNetworkAccessManager::Operation>{QNetworkAccessManager::PostOperation});
        const auto request = network.reply->request();
        QCOMPARE(request.url(), QUrl("https://api.minecraftservices.com/minecraft/profile/skins"));
        QCOMPARE(request.rawHeader("Authorization"), QByteArray("Bearer test-only"));
        QCOMPARE(request.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt(), int(QNetworkRequest::ManualRedirectPolicy));
        QVERIFY(network.payload.contains("slim"));
        QVERIFY(network.payload.contains(wardrobe.entries()[1].png));
        network.reply->complete(200, confirmation(First, "SLIM"));
        QCOMPARE(wardrobe.status(), Status::Applied);
        QCOMPARE(wardrobe.current(), 1);
        QCOMPARE(account->accountData()->minecraftProfile.currentCape, QString("untouched"));
        QCOMPARE(account->accountData()->minecraftProfile.skin.data, wardrobe.entries()[1].png);
        wardrobe.wear(0);
        network.reply->complete(204, {});
        QCOMPARE(network.operations.last(), QNetworkAccessManager::GetOperation);
        QCOMPARE(wardrobe.current(), 1);
        network.reply->complete(200, confirmation(First, "CLASSIC", "old"));
        QCOMPARE(wardrobe.history(), QList<int>({0, 1}));
        SkinWardrobe restored(QDir(dir.path()), &network);
        restored.setAccount(account);
        QCOMPARE(restored.history(), QList<int>({0, 1}));
        QCOMPARE(restored.current(), 0);
    }

    void neverInventsASuccessOrCrossesProfiles()
    {
        QTemporaryDir dir;
        Network network;
        SkinWardrobe wardrobe(QDir(dir.path()), &network);
        const auto account = player();
        wardrobe.setAccount(account);
        const auto path = writeFile(dir, "Givre.png", sample(Qt::cyan));
        wardrobe.importFile(path, Arms::Classic, true);
        network.reply->complete(403, {});
        QCOMPARE(wardrobe.status(), Status::Rejected);
        wardrobe.wear(1);
        network.reply->complete(429, {});
        QCOMPARE(wardrobe.status(), Status::RateLimited);
        for (const auto& response : {confirmation(Other), confirmation(First, "SLIM"), confirmation(First, "CLASSIC", "old"), QByteArray("{}")}) {
            wardrobe.wear(1);
            network.reply->complete(200, response);
            QCOMPARE(wardrobe.status(), Status::Unconfirmed);
            QCOMPARE(wardrobe.history(), QList<int>{0});
        }
        wardrobe.wear(1);
        wardrobe.setAccount(player(Other));
        QVERIFY(!wardrobe.busy());
        QCOMPARE(wardrobe.entries().size(), 1);
        wardrobe.setAccount(account);
        QCOMPARE(wardrobe.current(), 0);
        QCOMPARE(wardrobe.history(), QList<int>{0});
        QCOMPARE(wardrobe.entries().size(), 2);
    }

    void filePickerSupportsCancelImportAndDirectUpload()
    {
        QTemporaryDir dir;
        Network network;
        SkinWardrobe wardrobe(QDir(dir.path()), &network);
        SanctuaryWardrobePage page(&wardrobe);
        wardrobe.setAccount(player());
        page.opened();
        page.show();
        const auto path = writeFile(dir, "Marin.png", sample(Qt::blue));
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        auto choose = [&](const QString& action, bool cancel) {
            bool opened = false;
            QTimer::singleShot(0, &page, [&] {
                auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
                if (!dialog) return;
                opened = true;
                if (cancel) return dialog->reject();
                dialog->selectFile(path);
                static_cast<QDialog*>(dialog)->accept();
                if (dialog->isVisible()) dialog->reject();
            });
            page.findChild<QPushButton*>(action)->click();
            QVERIFY(opened);
        };
        choose("wardrobeUpload", true);
        QCOMPARE(wardrobe.entries().size(), 1);
        choose("wardrobeImport", false);
        QCOMPARE(wardrobe.entries().size(), 2);
        QCOMPARE(wardrobe.history(), QList<int>{0});
        QVERIFY(network.operations.isEmpty());
        choose("wardrobeUpload", false);
        QCOMPARE(network.operations.size(), 1);
        QCOMPARE(wardrobe.entries().size(), 2);
        network.reply->complete(200, confirmation());
        QCOMPARE(wardrobe.current(), 1);
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
    }

    void rendersAllSidesLayersArmsAndCapeWithDepth()
    {
        QImage skin(64, 64, QImage::Format_ARGB32);
        skin.fill(Qt::transparent);
        QPainter p(&skin);
        p.fillRect(0, 8, 8, 8, Qt::blue);
        p.fillRect(8, 8, 8, 8, Qt::red);
        p.fillRect(16, 8, 8, 8, Qt::yellow);
        p.fillRect(24, 8, 8, 8, Qt::green);
        p.fillRect(41, 9, 1, 1, Qt::magenta);
        p.fillRect(0, 16, 64, 16, Qt::cyan);
        p.fillRect(16, 48, 32, 16, Qt::cyan);
        p.end();
        const auto cape = QImage::fromData(capePng());
        auto view = [&](float angle, bool slim = false, bool withCape = false) {
            return WardrobeScene::renderModel({200, 350}, skin, slim, withCape ? cape : QImage(), angle, 0);
        };
        const auto front = view(0);
        QCOMPARE(front.pixelColor(0, 0), QColor(Qt::transparent));
        QCOMPARE(front.pixelColor(100, 55), QColor(Qt::red));
        QCOMPARE(front.pixelColor(72, 26), QColor(Qt::magenta));
        QCOMPARE(view(90).pixelColor(100, 55), QColor(Qt::blue));
        QCOMPARE(view(180).pixelColor(100, 55), QColor(Qt::green));
        QCOMPARE(view(270).pixelColor(100, 55), QColor(Qt::yellow));
        QCOMPARE(front, view(360));
        QVERIFY(front.pixelColor(177, 155).alpha() == 255);
        QVERIFY(view(0, true).pixelColor(177, 155).alpha() == 0);
        QCOMPARE(view(0, false, true).pixel(100, 175), front.pixel(100, 175));
        QVERIFY(view(180, false, true).pixel(100, 175) != view(180).pixel(100, 175));
        QCOMPARE(view(180).pixelColor(100, 175), QColor(Qt::cyan));
    }

    void previewCapeIsReadOnlyAndBoundToTheProfile()
    {
        QTemporaryDir dir;
        Network network;
        SkinWardrobe wardrobe(QDir(dir.path()), &network);
        const auto first = player();
        auto& profile = first->accountData()->minecraftProfile;
        auto& cape = profile.capes[profile.currentCape];
        cape.url = "https://textures.minecraft.net/texture/" + QString(64, 'a');
        cape.data = capePng();
        wardrobe.setAccount(first);
        QVERIFY(wardrobe.hasCape());
        QCOMPARE(wardrobe.previewCape().size(), QSize(64, 32));
        QVERIFY(network.operations.isEmpty());
        cape.data.clear();
        wardrobe.setAccount(first);
        QVERIFY(wardrobe.previewCape().isNull());
        QVERIFY(wardrobe.loadingCape());
        QVERIFY(!wardrobe.busy());
        QVERIFY(wardrobe.previewCape().isNull());
        QCOMPARE(network.operations.size(), 1);
        QCOMPARE(network.operations.first(), QNetworkAccessManager::GetOperation);
        QVERIFY(!network.reply->request().hasRawHeader("Authorization"));
        network.reply->complete(200, capePng());
        QCOMPARE(wardrobe.previewCape().size(), QSize(64, 32));
        cape.url = "https://textures.minecraft.net.example.com/texture/1234";
        wardrobe.setAccount(first);
        QVERIFY(wardrobe.previewCape().isNull());
        QCOMPARE(network.operations.size(), 1);
        cape.url = "https://textures.minecraft.net/texture/" + QString(64, 'b');
        wardrobe.setAccount(first);
        QVERIFY(wardrobe.previewCape().isNull());
        QVERIFY(wardrobe.loadingCape());
        wardrobe.setAccount(player(Other));
        QVERIFY(!wardrobe.loadingCape());
        QVERIFY(!wardrobe.hasCape());
        QVERIFY(wardrobe.previewCape().isNull());
        QCOMPARE(profile.currentCape, QString("untouched"));
    }

    void showsTheEquippedCapeOnlyForItsOwner()
    {
        QTemporaryDir dir;
        Network network;
        SkinWardrobe wardrobe(QDir(dir.path()), &network);
        const auto first = player();
        auto& profile = first->accountData()->minecraftProfile;
        profile.capes[profile.currentCape].url = "https://textures.minecraft.net/texture/" + QString(64, 'c');
        SanctuaryWardrobePage page(&wardrobe);
        wardrobe.setAccount(first);
        QVERIFY(network.operations.isEmpty());
        page.opened();
        page.show();
        auto* toggle = page.findChild<QPushButton*>("wardrobePreviewCape");
        auto* status = page.findChild<QLabel*>("wardrobeModel");
        QVERIFY(toggle && status);
        QVERIFY(toggle->isChecked());
        QCOMPARE(status->text(), QString("Chargement…"));
        QVERIFY(network.reply);
        network.reply->complete(200, capePng());
        QCOMPARE(status->text(), QString("Cape Java"));
        toggle->click();
        QCOMPARE(status->text(), QString("Sans cape"));
        toggle->click();
        QCOMPARE(status->text(), QString("Cape Java"));
        wardrobe.setAccount(player(Other));
        QVERIFY(!toggle->isChecked());
        QCOMPARE(status->text(), QString("Sans cape"));
        QCOMPARE(network.operations.size(), 1);
        QCOMPARE(profile.currentCape, QString("untouched"));
    }

    void nativePagePreviewsFavoritesAndHistoryBeforeWearing()
    {
        QTemporaryDir dir;
        Network network;
        SkinWardrobe wardrobe(QDir(dir.path()), &network);
        SanctuaryWorkspace workspace;
        auto* page = new SanctuaryWardrobePage(&wardrobe);
        workspace.setPages({new NeighborPage("home"), page, new NeighborPage("news"), new NeighborPage("map"),
                            new NeighborPage("wiki"), new NeighborPage("mods"), new NeighborPage("resourcepacks"),
                            new NeighborPage("shaderpacks"), new NeighborPage("screenshots"), new NeighborPage("settings")});
        workspace.resize(1000, 680);
        workspace.show();
        QVERIFY(workspace.selectPage("wardrobe"));
        auto button = [&](const QString& id) { return workspace.findChild<QPushButton*>(id); };
        QVERIFY(button("wardrobeLogin")->isVisible());
        QVERIFY(!button("wardrobeUpload")->isVisible());
        QCOMPARE(button("nav-wardrobe")->property("navGroup").toString(), QString("community"));
        QVERIFY(button("nav-home")->y() < button("nav-wardrobe")->y());
        QVERIFY(button("nav-wardrobe")->y() < button("nav-news")->y());
        QVERIFY(!button("workspaceSave")->isVisible());
        const auto account = player();
        wardrobe.setAccount(account);
        QVERIFY(button("wardrobeUpload")->isEnabled());
        wardrobe.rename(0, "Éclaireur");
        int number = 0;
        for (const auto& name : {"Marin", "Alchimiste", "Abeille", "Plongeur", "Givre"}) {
            const QColor colors[] = {QColor("#304c79"), QColor("#653693"), QColor("#eda836"), QColor("#225358"), QColor("#6eaccd")};
            const auto path = writeFile(dir, QString::fromUtf8(name) + ".png", sample(colors[number], 64, number % 2 == 0));
            wardrobe.importFile(path, Arms::Auto, false);
            ++number;
        }
        wardrobe.setFavorite(0, true);
        auto* favorite = page->findChild<QToolButton*>("favorite-1");
        QVERIFY(favorite);
        favorite->setFocus();
        QTest::mouseClick(favorite, Qt::LeftButton);
        QVERIFY(wardrobe.entries()[1].favorite);
        QCOMPARE(workspace.focusWidget(), page->findChild<QToolButton*>("favorite-1"));
        QTest::mouseClick(button("skin-1"), Qt::LeftButton);
        QCOMPARE(page->findChild<QLabel*>("wardrobeName")->text(), QString("Marin"));
        QVERIFY(button("wardrobeWear")->isEnabled());
        QCoreApplication::processEvents();
        QVERIFY2(workspace.width() <= 1000, qPrintable(QString("Workspace width: %1").arg(workspace.width())));
        QVERIFY(button("skin-3")->geometry().bottom() > button("skin-0")->geometry().bottom());
        if (qEnvironmentVariableIsSet("SANCTUARY_WARDROBE_CAPTURE"))
            QVERIFY(workspace.grab().save(qEnvironmentVariable("SANCTUARY_WARDROBE_CAPTURE")));
        QVERIFY(!button("wardrobeFlip"));
        auto* scene = page->findChild<WardrobeScene*>("wardrobeScene");
        QVERIFY(scene);
        QVERIFY(button("wardrobePreviewSlim")->isChecked());
        const auto firstView = scene->grab().toImage();
        const auto yaw = scene->yaw();
        QTest::mousePress(scene, Qt::LeftButton, Qt::NoModifier, QPoint(30, 65));
        QTest::mouseMove(scene, QPoint(120, 115));
        QTest::mouseRelease(scene, Qt::LeftButton, Qt::NoModifier, QPoint(120, 115));
        QVERIFY(scene->yaw() != yaw && scene->pitch() > 9);
        QTest::mouseDClick(scene, Qt::LeftButton);
        QCOMPARE(scene->yaw(), yaw);
        QCOMPARE(scene->pitch(), 9.f);
        QTest::mouseClick(button("wardrobePreviewWide"), Qt::LeftButton);
        QVERIFY(scene->grab().toImage() != firstView);
        QVERIFY(wardrobe.entries()[1].slim);
        QTest::mouseClick(button("wardrobePreviewSlim"), Qt::LeftButton);
        for (int i = 0; i < 12; ++i) QTest::keyClick(scene, Qt::Key_Right);
        const auto back = scene->grab().toImage();
        QVERIFY(back != firstView);
        QTest::mouseClick(button("wardrobePreviewCape"), Qt::LeftButton);
        QVERIFY(scene->grab().toImage() != back);
        QCOMPARE(page->findChild<QLabel*>("wardrobeModel")->text(), QString("Cape d’essai"));
        if (qEnvironmentVariableIsSet("SANCTUARY_WARDROBE_CAPTURE"))
            QVERIFY(workspace.grab().save(qEnvironmentVariable("SANCTUARY_WARDROBE_CAPTURE") + ".cape.png"));
        QTest::mouseClick(button("wardrobePreviewCape"), Qt::LeftButton);
        QCOMPARE(scene->grab().toImage(), back);
        for (int i = 0; i < 12; ++i) QTest::keyClick(scene, Qt::Key_Right);
        QCOMPARE(scene->grab().toImage(), firstView);
        QCOMPARE(wardrobe.current(), 0);
        QCOMPARE(wardrobe.history().size(), 1);
        QCOMPARE(account->accountData()->minecraftProfile.currentCape, QString("untouched"));
        QTest::mouseClick(button("wardrobe-favorites"), Qt::LeftButton);
        QVERIFY(button("skin-1"));
        QVERIFY(!button("skin-2"));
        QTest::mouseClick(button("wardrobe-history"), Qt::LeftButton);
        QVERIFY(!button("skin-1"));
        QVERIFY(network.operations.isEmpty());
        QTest::mouseClick(button("wardrobe-all"), Qt::LeftButton);
        QTest::mouseClick(button("wardrobeWear"), Qt::LeftButton);
        QVERIFY(!button("wardrobeUpload")->isEnabled());
        network.reply->complete(200, confirmation(First, "SLIM"));
        QTest::mouseClick(button("wardrobe-history"), Qt::LeftButton);
        QVERIFY(button("skin-1"));
        QTest::mouseClick(button("skin-0"), Qt::LeftButton);
        QCOMPARE(wardrobe.current(), 1);
        QCOMPARE(network.operations.size(), 1);
        QVERIFY(button("wardrobeWear")->isEnabled());
        workspace.setGameBusy(false, true);
        QVERIFY(button("nav-wardrobe")->isEnabled());
        wardrobe.setPlaying(true);
        QVERIFY(!button("wardrobeWear")->isEnabled());
        QVERIFY(!button("wardrobeUpload")->isEnabled());
        page->setFrench(false);
        workspace.setFrench(false);
        QCOMPARE(workspace.currentTitle(), QString("Wardrobe"));
        QCOMPARE(button("wardrobe-history")->text(), QString("History"));
        QCOMPARE(button("wardrobePreviewSlim")->text(), QString("Slim"));
        wardrobe.setAccount(nullptr);
        QVERIFY(!button("skin-0"));
        QVERIFY(page->findChild<QLabel*>("wardrobeName")->text().isEmpty());
    }
};

QTEST_MAIN(SanctuaryWardrobeTest)
#include "SanctuaryWardrobe_test.moc"
