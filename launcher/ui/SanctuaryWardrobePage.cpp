// SPDX-License-Identifier: GPL-3.0-only
#include "SanctuaryWardrobePage.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QLineEdit>
#include <QFileDialog>
#include <QGridLayout>
#include <QInputDialog>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>

#include "SanctuaryAppearance.h"
#include "minecraft/skins/SkinWardrobe.h"

namespace {
QLabel* label(const QString& id)
{
    auto* result = new QLabel;
    result->setObjectName(id);
    result->setTextFormat(Qt::PlainText);
    return result;
}

QPushButton* button(const QString& id)
{
    auto* result = new QPushButton;
    result->setObjectName(id);
    result->setCursor(Qt::PointingHandCursor);
    return result;
}

// Orthographic projection of both layers of the Java skin. The same painter
// is used for the scene and thumbnails, without a graphics context.
void drawPlayer(QPainter& painter, const QRectF& rect, const SkinWardrobe::Entry& skin, bool back)
{
    painter.save();
    const qreal scale = qMin(rect.width() / 20, rect.height() / 37);
    painter.translate(rect.center().x(), rect.center().y() - 16 * scale);
    painter.scale(scale, scale);
    const int arm = skin.slim ? 3 : 4;
    auto box = [&](int x, int y, int w, int h, int d, QPoint uv, QPoint overlay) {
        const qreal z = d * .5;
        auto plane = [&](qreal ax, qreal ay, qreal bx, qreal by, qreal depth, QRect face, QColor shade, bool rotate = false) {
            painter.save();
            painter.setTransform(QTransform(ax, ay, bx, by, x + depth * .46, y - x * .13 + depth * .28), true);
            const QRectF area(QPointF(0, 0), face.size());
            if (rotate) {
                painter.translate(area.width(), area.height());
                painter.scale(-1, -1);
            }
            painter.drawImage(area, skin.texture, face.translated(uv));
            painter.drawImage(area, skin.texture, face.translated(overlay));
            if (shade.alpha()) painter.fillRect(area, shade);
            painter.restore();
        };
        plane(.46, .28, 0, 1, -z, {back ? d + w : 0, d, d, h}, QColor(12, 21, 43, 62));
        plane(1, -.13, .46, .28, -z, {d, 0, w, d}, QColor(255, 255, 235, 26), back);
        plane(1, -.13, 0, 1, z, {back ? d * 2 + w : d, d, w, h}, Qt::transparent);
    };
    for (bool left : {true, false}) {
        const bool originalLeft = left != back;
        box(left ? 0 : -4, 20, 4, 12, 4, originalLeft ? QPoint(16, 48) : QPoint(0, 16),
            originalLeft ? QPoint(0, 48) : QPoint(0, 32));
    }
    const auto armBox = [&](bool left) {
        const bool originalLeft = left != back;
        box(left ? 4 : -4 - arm, 8, arm, 12, 4, originalLeft ? QPoint(32, 48) : QPoint(40, 16),
            originalLeft ? QPoint(48, 48) : QPoint(40, 32));
    };
    armBox(true);
    box(-4, 8, 8, 12, 4, {16, 16}, {16, 32});
    armBox(false);
    box(-4, 0, 8, 8, 8, {0, 0}, {32, 0});
    painter.restore();
}

QPixmap portrait(const SkinWardrobe::Entry& entry)
{
    QImage face = entry.texture.copy(8, 8, 8, 8);
    QPainter painter(&face);
    painter.drawImage(0, 0, entry.texture, 40, 8, 8, 8);
    painter.end();
    return QPixmap::fromImage(face.scaled(32, 32));
}

QPixmap thumbnail(const SkinWardrobe::Entry& entry, qreal ratio)
{
    const QSize size(76, 118);
    QPixmap result(size * ratio);
    result.setDevicePixelRatio(ratio);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    drawPlayer(painter, QRectF(QPointF(), size), entry, false);
    return result;
}
}

class WardrobeScene final : public QWidget {
public:
    void display(const SkinWardrobe::Entry& skin, bool back, const QString& tag)
    {
        m_skin = skin;
        m_back = back;
        m_tag = tag;
        setAccessibleName(tag + " · " + skin.name);
        update();
    }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        QPainterPath clip;
        clip.addRoundedRect(rect(), 8, 8);
        p.setClipPath(clip);
        const bool dark = SanctuaryAppearance::isDark();
        QLinearGradient sky(0, 0, 0, height() * .73);
        sky.setColorAt(0, dark ? QColor("#223858") : QColor("#9cd8f7"));
        sky.setColorAt(1, dark ? QColor("#aa8076") : QColor("#ffefc2"));
        p.fillRect(rect(), sky);
        p.save();
        p.scale(width() / 100., height() / 100.);
        p.fillRect(77, 14, 10, 10, QColor("#fffad3"));
        for (auto cloud : {QPoint(-5, 23), QPoint(62, 29), QPoint(84, 32), QPoint(17, 18)}) {
            p.fillRect(cloud.x(), cloud.y(), 22, 3, QColor(255, 255, 255, 140));
            p.fillRect(cloud.x() + 5, cloud.y() - 2, 11, 2, QColor(255, 255, 255, 140));
        }
        const QColor hills[] = {QColor("#85bcc9"), QColor("#6aa6a1"), QColor("#488576")};
        for (int layer = 0; layer < 3; ++layer) {
            for (int x = 0; x < 100; x += 3) {
                int y = 43 + layer * 13 + qRound(6 * std::cos(x * .113 + layer * 2) + 7 * std::sin(x * .066 - 1) + 2 * std::cos(x * .41));
                p.fillRect(x, y, 3, 100 - y, hills[layer]);
            }
        }
        for (int x : {6, 17, 25, 81, 92, 100}) {
            const int s = x % 2 ? 1 : 2;
            p.fillRect(x - 1, 80 - 12 * s, 2, 15 * s, QColor("#395b52"));
            for (int j = 0; j < 4; ++j) {
                const int w = 1 + j * s;
                p.fillRect(x - w, 80 - 16 * s + j * 4 * s, w * 2 + 1, 5 * s, QColor(j % 2 ? "#307365" : "#397f69"));
            }
        }
        p.fillRect(0, 82, 100, 18, QColor("#8ebc66"));
        for (int i = 0; i < 115; ++i)
            p.fillRect(i * 37 % 99, 82 + (i * 13 + i * i) % 18, 2 + i % 3, 1, QColor(i % 2 ? "#a1ca73" : "#7cad56"));
        for (int x : {7, 18, 91, 82, 13}) {
            const int y = 87 + x % 9;
            p.fillRect(x, y, 1, 3, QColor("#467944"));
            p.fillRect(x - 1, y - 1, 3, 2, QColor(x % 3 ? "#fff5b4" : "#ffb294"));
        }
        if (dark) p.fillRect(0, 0, 100, 100, QColor(17, 31, 66, 85));
        p.fillRect(26, 91, 48, 3, QColor(51, 87, 68, 85));
        p.restore();
        if (m_skin.texture.isNull()) return;
        drawPlayer(p, QRectF(0, height() * .04, width(), height() * .93), m_skin, m_back);
        const QRect badge(9, 9, p.fontMetrics().horizontalAdvance(m_tag) + 16, 24);
        p.setPen(Qt::NoPen);
        p.setBrush(palette().color(QPalette::Window));
        p.drawRoundedRect(badge, 4, 4);
        p.setPen(palette().color(QPalette::WindowText));
        p.drawText(badge, Qt::AlignCenter, m_tag);
    }
private:
    SkinWardrobe::Entry m_skin;
    QString m_tag;
    bool m_back = false;
};

SanctuaryWardrobePage::SanctuaryWardrobePage(SkinWardrobe* wardrobe, QWidget* parent)
    : QWidget(parent), m_wardrobe(wardrobe)
{
    setObjectName("sanctuaryWardrobe");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 8, 0, 0);
    layout->setSpacing(14);
    auto* header = new QHBoxLayout;
    m_head = label("wardrobeHead");
    header->addWidget(m_head);
    auto* profile = new QVBoxLayout;
    profile->setSpacing(2);
    m_profile = label("wardrobeProfile");
    m_profile->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_scope = label("wardrobeScope");
    m_scope->setWordWrap(true);
    profile->addWidget(m_profile);
    profile->addWidget(m_scope);
    header->addLayout(profile, 1);
    m_login = button("wardrobeLogin");
    header->addWidget(m_login);
    m_arms = new QComboBox;
    m_arms->setObjectName("wardrobeArms");
    m_arms->addItems({QString(), QString(), QString()});
    header->addWidget(m_arms);
    m_import = button("wardrobeImport");
    m_upload = button("wardrobeUpload");
    header->addWidget(m_import);
    header->addWidget(m_upload);
    layout->addLayout(header);
    auto* line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFixedHeight(1);
    line->setObjectName("wardrobeLine");
    layout->addWidget(line);

    m_body = new QWidget;
    auto* columns = new QHBoxLayout(m_body);
    columns->setContentsMargins(0, 0, 0, 0);
    columns->setSpacing(20);
    auto* preview = new QVBoxLayout;
    preview->setSpacing(12);
    m_scene = new WardrobeScene;
    m_scene->setObjectName("wardrobeScene");
    m_scene->setMinimumSize(218, 228);
    preview->addWidget(m_scene, 1);
    auto* caption = new QHBoxLayout;
    auto* labels = new QVBoxLayout;
    labels->setSpacing(2);
    m_name = label("wardrobeName");
    m_name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_model = label("wardrobeModel");
    labels->addWidget(m_name);
    labels->addWidget(m_model);
    caption->addLayout(labels, 1);
    m_rename = button("wardrobeRename");
    m_rename->setText(QString::fromUtf8("✎"));
    caption->addWidget(m_rename);
    m_flip = button("wardrobeFlip");
    caption->addWidget(m_flip);
    preview->addLayout(caption);
    m_wear = button("wardrobeWear");
    m_wear->setMinimumHeight(40);
    preview->addWidget(m_wear);
    columns->addLayout(preview, 34);

    auto* catalog = new QVBoxLayout;
    auto* tabs = new QHBoxLayout;
    tabs->setSpacing(12);
    for (const auto& id : {"all", "favorites", "history"}) {
        const auto tab = m_tabs.size();
        auto* item = button("wardrobe-" + QString::fromLatin1(id));
        item->setCheckable(true);
        item->setProperty("wardrobeTab", true);
        tabs->addWidget(item);
        m_tabs.append(item);
        connect(item, &QPushButton::clicked, this, [this, tab] {
            m_tab = tab;
            m_scroll->verticalScrollBar()->setValue(0);
            refresh();
        });
    }
    tabs->addStretch();
    catalog->addLayout(tabs);
    m_scroll = new QScrollArea;
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    catalog->addWidget(m_scroll, 1);
    columns->addLayout(catalog, 66);
    layout->addWidget(m_body, 1);
    m_status = label("wardrobeStatus");
    m_status->setWordWrap(true);
    layout->addWidget(m_status);
    connect(m_login, &QPushButton::clicked, this, &SanctuaryWardrobePage::connectRequested);
    connect(m_import, &QPushButton::clicked, this, [this] { chooseFile(false); });
    connect(m_upload, &QPushButton::clicked, this, [this] { chooseFile(true); });
    connect(m_flip, &QPushButton::clicked, this, [this] { m_back = !m_back; showPreview(); });
    connect(m_wear, &QPushButton::clicked, this, [this] { m_wardrobe->wear(m_selection); });
    connect(m_rename, &QPushButton::clicked, this, [this] {
        if (m_selection < 0) return;
        const int generation = m_profileGeneration;
        bool accepted = false;
        const auto name = QInputDialog::getText(this, text("Renommer le skin", "Rename skin"), text("Nom", "Name"),
                                                QLineEdit::Normal, m_wardrobe->entries()[m_selection].name, &accepted);
        if (accepted && generation == m_profileGeneration) m_wardrobe->rename(m_selection, name);
    });
    connect(wardrobe, &SkinWardrobe::profileChanged, this, [this] {
        ++m_profileGeneration;
        m_tab = 0;
        m_selection = -1;
        m_back = false;
        m_arms->setCurrentIndex(0);
    });
    connect(wardrobe, &SkinWardrobe::changed, this, [this] {
        // Avoid building every thumbnail during sign-in. Clear a disconnected
        // profile immediately even when another page is open.
        if (isOpened || isVisible() || !m_wardrobe->available()) refresh();
    });
    new SanctuaryAppearance::PaletteWatcher(this, [this] { applyAppearance(); });
    refresh();
}

QString SanctuaryWardrobePage::text(const char* fr, const char* en) const
{
    return QString::fromUtf8(m_french ? fr : en);
}

void SanctuaryWardrobePage::setFrench(bool french)
{
    if (m_french == french) return;
    m_french = french;
    refresh();
}

void SanctuaryWardrobePage::openedImpl()
{
    refresh();
}

void SanctuaryWardrobePage::chooseFile(bool wearNow)
{
    const int generation = m_profileGeneration;
    const auto title = wearNow ? text("Choisir et porter sur le profil Java de %1", "Choose and wear on %1’s Java profile").arg(m_wardrobe->player())
                               : text("Importer dans la garde-robe", "Import into wardrobe");
    const auto file = QFileDialog::getOpenFileName(this, title, {}, "PNG (*.png *.PNG)");
    if (file.isEmpty() || generation != m_profileGeneration) return;
    const auto index = m_wardrobe->importFile(file, static_cast<SkinWardrobe::Arms>(m_arms->currentIndex()), wearNow);
    if (index < 0) return;
    m_tab = 0;
    m_selection = index;
    m_back = false;
    refresh();
    if (auto* tile = m_scroll->findChild<QPushButton*>("skin-" + QString::number(index)))
        m_scroll->ensureWidgetVisible(tile);
}

QString SanctuaryWardrobePage::statusText() const
{
    using Status = SkinWardrobe::Status;
    switch (m_wardrobe->status()) {
    case Status::InvalidImage:
        return text("Choisissez un PNG de 64 × 64 ou 64 × 32 pixels (512 Ko maximum).",
                    "Choose a 64 × 64 or 64 × 32 PNG (up to 512 KB).");
    case Status::InvalidName: return text("Donnez un nom au skin.", "Enter a skin name.");
    case Status::ReadError:
        return text("Impossible de lire la garde-robe. Le fichier existant est conservé.",
                    "Unable to read the wardrobe. The existing file has been preserved.");
    case Status::WriteError:
        return text("Impossible d’enregistrer la collection sur ce poste. Vérifiez le dossier de la garde-robe.",
                    "Could not save your collection locally. Check your wardrobe folder.");
    case Status::MissingSkin:
        return text("Skin actuel indisponible. Actualisez le compte Microsoft avant de changer de skin.",
                    "Current skin unavailable. Refresh your Microsoft account before changing skins.");
    case Status::Uploading: return text("Envoi du skin à Minecraft…", "Uploading skin to Minecraft…");
    case Status::Rejected:
        return text("Minecraft a refusé le skin. Vérifiez votre connexion Microsoft puis réessayez.",
                    "Minecraft rejected this skin. Check your Microsoft sign-in and try again.");
    case Status::RateLimited:
        return text("Trop de changements rapprochés. Réessayez plus tard.", "Too many changes. Try again later.");
    case Status::Unconfirmed:
        return text("Changement non confirmé. Actualisez votre profil Minecraft avant de réessayer.",
                    "Change unconfirmed. Refresh your Minecraft profile before retrying.");
    case Status::Applied: return text("Skin appliqué au profil Minecraft Java.", "Skin applied to your Minecraft Java profile.");
    case Status::Imported: return text("Skin enregistré dans Mes skins.", "Saved to My skins.");
    case Status::Ready: break;
    }
    if (m_wardrobe->available() && !m_wardrobe->canWear())
        return text("Vous pourrez changer de skin quand le jeu sera fermé et le compte disponible.",
                    "You can change skins once the game is closed and the account is available.");
    return {};
}

void SanctuaryWardrobePage::refresh()
{
    const bool ready = m_wardrobe->available();
    const auto current = m_wardrobe->current();
    const auto& entries = m_wardrobe->entries();
    if (m_selection < 0 || m_selection >= entries.size()) m_selection = current;
    m_head->setVisible(current >= 0);
    if (current >= 0) m_head->setPixmap(portrait(entries[current]));
    else m_head->clear();
    const auto name = current < 0 ? m_wardrobe->player() : text("%1 porte %2", "%1 is wearing %2").arg(m_wardrobe->player(), entries[current].name);
    m_profile->setText(name.isEmpty() ? text("Connectez votre compte Minecraft Java", "Sign in to your Minecraft Java account") : name);
    m_profile->setToolTip(m_profile->text().toHtmlEscaped());
    m_scope->setText(text("Profil Minecraft Java · Tous les serveurs", "Minecraft Java profile · All servers"));
    m_login->setText(text("Connexion Microsoft", "Sign in with Microsoft"));
    m_login->setVisible(m_wardrobe->player().isEmpty());
    m_arms->setItemText(0, text("Modèle auto", "Auto model"));
    m_arms->setItemText(1, text("Bras classiques", "Classic arms"));
    m_arms->setItemText(2, text("Bras fins", "Slim arms"));
    m_arms->setAccessibleName(text("Modèle à l’import", "Import model"));
    m_arms->setToolTip(text("Modèle du prochain PNG. Les anciens skins 64 × 32 gardent les bras classiques.",
                          "Model for the next PNG. Legacy 64 × 32 skins keep classic arms."));
    m_import->setText(text("Importer…", "Import…"));
    m_import->setToolTip(text("Ajouter un PNG à la collection sans le porter.", "Add a PNG to your collection without wearing it."));
    m_upload->setText(text("Choisir et porter un PNG…", "Choose and wear a PNG…"));
    m_upload->setToolTip(text("Le PNG choisi sera immédiatement envoyé au profil Java de %1.",
                              "The selected PNG will be uploaded immediately to %1’s Java profile.").arg(m_wardrobe->player()));
    m_upload->setEnabled(m_wardrobe->canWear());
    m_import->setEnabled(!m_wardrobe->busy());
    m_arms->setEnabled(!m_wardrobe->busy());
    m_arms->setVisible(ready);
    m_import->setVisible(ready);
    m_upload->setVisible(ready);
    m_tabs[0]->setText(text("Mes skins", "My skins"));
    m_tabs[1]->setText(text("Favoris", "Favorites"));
    m_tabs[2]->setText(text("Historique", "History"));
    for (int i = 0; i < m_tabs.size(); ++i) m_tabs[i]->setChecked(i == m_tab);
    m_body->setVisible(ready);
    m_status->setText(statusText());
    m_status->setVisible(!m_status->text().isEmpty());
    showPreview();
    rebuildCollection();
}

void SanctuaryWardrobePage::showPreview()
{
    const bool selected = m_selection >= 0;
    const bool worn = selected && m_selection == m_wardrobe->current();
    const auto skin = selected ? m_wardrobe->entries()[m_selection] : SkinWardrobe::Entry();
    m_scene->display(skin, m_back, worn ? text("Porté", "Wearing") : text("Aperçu", "Preview"));
    m_name->setText(skin.name);
    m_name->setToolTip(skin.name.toHtmlEscaped());
    m_model->setText(!selected ? QString() : skin.slim ? text("Bras fins", "Slim arms") : text("Bras classiques", "Classic arms"));
    m_flip->setText(m_back ? text("Face", "Front") : text("Dos", "Back"));
    m_flip->setEnabled(selected);
    m_rename->setToolTip(text("Renommer le skin", "Rename skin"));
    m_rename->setAccessibleName(m_rename->toolTip());
    m_rename->setEnabled(selected && !m_wardrobe->busy());
    m_wear->setText(worn ? text("✓ Skin porté", "✓ Currently wearing") : text("Porter ce skin", "Wear this skin"));
    m_wear->setEnabled(selected && !worn && m_wardrobe->canWear());
}

void SanctuaryWardrobePage::rebuildCollection()
{
    const auto& entries = m_wardrobe->entries();
    const bool history = m_tab == 2;
    QList<int> rows;
    if (history) rows = m_wardrobe->history();
    else {
        for (int i = 0; i < entries.size(); ++i)
            if (m_tab == 0 || entries[i].favorite) rows.append(i);
    }
    auto* content = new QWidget;
    auto* grid = new QGridLayout(content);
    grid->setContentsMargins(0, 4, 4, 4);
    grid->setSpacing(10);
    const int columns = history ? 1 : 3;
    for (int i = 0; i < columns; ++i) grid->setColumnStretch(i, 1);
    auto* group = new QButtonGroup(content);
    for (int position = 0; position < rows.size(); ++position) {
        const int index = rows[position];
        const auto& entry = entries[index];
        const bool current = index == m_wardrobe->current();
        auto* tile = button("skin-" + QString::number(index));
        tile->setProperty("wardrobeTile", true);
        tile->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        tile->setFixedHeight(history ? 65 : 174);
        tile->setCheckable(true);
        group->addButton(tile);
        tile->setChecked(index == m_selection);
        tile->setAccessibleName(entry.name + (current ? text(", skin porté", ", currently wearing") : QString()));
        tile->setToolTip(entry.name.toHtmlEscaped());
        auto* parts = new QGridLayout(tile);
        parts->setContentsMargins(6, 5, 6, 6);
        parts->setSpacing(2);
        auto* art = label("wardrobeArt");
        art->setPixmap(history ? portrait(entry) : thumbnail(entry, devicePixelRatioF()));
        auto* title = label("wardrobeTitle");
        title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        title->setAlignment(history ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter);
        title->setText(title->fontMetrics().elidedText(entry.name, Qt::ElideRight, history ? 270 : 112));
        for (auto* item : {art, title}) item->setAttribute(Qt::WA_TransparentForMouseEvents);
        if (history) {
            parts->setHorizontalSpacing(12);
            parts->addWidget(art, 0, 0, 2, 1, Qt::AlignCenter);
            parts->addWidget(title, 0, 1);
            auto* stamp = label("wardrobeDate");
            const QLocale locale(m_french ? QLocale::French : QLocale::English);
            stamp->setText(locale.toString(QDateTime::fromMSecsSinceEpoch(entry.lastWorn), "d MMM yyyy · HH:mm"));
            stamp->setAttribute(Qt::WA_TransparentForMouseEvents);
            parts->addWidget(stamp, 1, 1);
            parts->setColumnStretch(1, 1);
        } else {
            parts->addWidget(art, 0, 0, 1, 3, Qt::AlignCenter);
            parts->addWidget(title, 1, 0, 1, 3);
            parts->setRowStretch(0, 1);
            parts->setColumnStretch(1, 1);
        }
        if (current) {
            auto* badge = label("wardrobeCheck");
            badge->setText(history ? text("✓ Porté", "✓ Wearing") : QStringLiteral("✓"));
            badge->setAttribute(Qt::WA_TransparentForMouseEvents);
            parts->addWidget(badge, 0, history ? 2 : 0, history ? 2 : 1, 1, history ? Qt::AlignCenter : Qt::AlignTop | Qt::AlignLeft);
        }
        auto* favorite = new QToolButton(tile);
        favorite->setObjectName("favorite-" + QString::number(index));
        favorite->setFocusPolicy(Qt::StrongFocus);
        favorite->setCheckable(true);
        favorite->setChecked(entry.favorite);
        favorite->setEnabled(!m_wardrobe->busy());
        favorite->setText(entry.favorite ? QStringLiteral("★") : QStringLiteral("☆"));
        favorite->setToolTip(entry.favorite ? text("Retirer des favoris", "Remove from favorites") : text("Ajouter aux favoris", "Add to favorites"));
        favorite->setAccessibleName(favorite->toolTip() + " · " + entry.name);
        favorite->setCursor(Qt::PointingHandCursor);
        parts->addWidget(favorite, 0, history ? 3 : 2, history ? 2 : 1, 1, history ? Qt::AlignCenter : Qt::AlignTop | Qt::AlignRight);
        grid->addWidget(tile, position / columns, position % columns);
        connect(tile, &QPushButton::clicked, this, [this, index] {
            m_selection = index;
            m_back = false;
            showPreview();
        });
        connect(favorite, &QToolButton::clicked, this, [this, index](bool value) { m_wardrobe->setFavorite(index, value); });
    }
    if (rows.isEmpty()) {
        auto* empty = label("wardrobeEmpty");
        empty->setText(m_tab == 1 ? text("Cliquez sur ☆ pour ajouter un favori.", "Click ☆ to add a favorite.")
                                  : text("Aucun skin pour le moment.", "No skins yet."));
        grid->addWidget(empty, 0, 0, 1, columns, Qt::AlignCenter);
    }
    grid->setRowStretch(grid->rowCount(), 1);
    const int scroll = m_scroll->verticalScrollBar()->value();
    QAbstractButton* restoreFocus = nullptr;
    if (auto* previous = m_scroll->widget()) {
        // takeWidget() detaches the viewport contents before Qt moves focus.
        // On Windows, moving it then can scroll to a child of a null widget.
        auto* focused = window()->focusWidget();
        if (focused && previous->isAncestorOf(focused)) {
            restoreFocus = content->findChild<QAbstractButton*>(focused->objectName());
            m_tabs[m_tab]->setFocus(Qt::OtherFocusReason);
        }
        previous->hide();
        m_scroll->takeWidget()->deleteLater();
    }
    m_scroll->setWidget(content);
    m_scroll->verticalScrollBar()->setValue(scroll);
    if (restoreFocus && restoreFocus->isEnabled()) restoreFocus->setFocus(Qt::OtherFocusReason);
}

void SanctuaryWardrobePage::applyAppearance()
{
    SanctuaryAppearance::apply(this, QStringLiteral(R"(
        #sanctuaryWardrobe QLabel { background: transparent; }
        #sanctuaryWardrobe #wardrobeLine { background: @border; border: 0; }
        #sanctuaryWardrobe #wardrobeProfile, #sanctuaryWardrobe #wardrobeName { font-size: 15px; font-weight: 600; }
        #sanctuaryWardrobe #wardrobeScope, #sanctuaryWardrobe #wardrobeModel, #sanctuaryWardrobe #wardrobeDate,
        #sanctuaryWardrobe #wardrobeEmpty { font-size: 12px; color: @muted; }
        #sanctuaryWardrobe #wardrobeStatus { color: @text; background: @panel; border-radius: 6px; padding: 9px; }
        #sanctuaryWardrobe QPushButton { padding: 7px 10px; border-radius: 6px; }
        #sanctuaryWardrobe QPushButton[wardrobeTab] {
            background: transparent; color: @muted; padding: 8px 3px; border: none; border-radius: 0; border-bottom: 2px solid transparent;
        }
        #sanctuaryWardrobe QPushButton[wardrobeTab]:checked {
            color: @text; font-weight: 600; border-bottom: 2px solid @link;
        }
        #sanctuaryWardrobe QPushButton[wardrobeTab]:hover, #sanctuaryWardrobe QPushButton[wardrobeTab]:focus { color: @link; }
        #sanctuaryWardrobe QPushButton[wardrobeTile] { padding: 0; background: @panel; border: 2px solid transparent; border-radius: 8px; }
        #sanctuaryWardrobe QPushButton[wardrobeTile]:hover { background: @hover; }
        #sanctuaryWardrobe QPushButton[wardrobeTile]:focus { border-color: @controlBorder; }
        #sanctuaryWardrobe QPushButton[wardrobeTile]:checked { background: @selected; border-color: @link; }
        #sanctuaryWardrobe QLabel#wardrobeTitle { color: @text; font-weight: 500; }
        #sanctuaryWardrobe QToolButton { font-size: 19px; color: @muted; padding: 1px; border: none; background: transparent; }
        #sanctuaryWardrobe QToolButton:checked { color: #e9a323; }
        #sanctuaryWardrobe QToolButton:hover, #sanctuaryWardrobe QToolButton:focus { background: @alertPanel; color: @alertText; }
        #sanctuaryWardrobe QLabel#wardrobeCheck { color: @greenText; background: @greenPanel; padding: 2px 5px; border-radius: 9px; font-weight: 600; }
        #sanctuaryWardrobe #wardrobeUpload { color: @greenText; background: @greenPanel; border: 1px solid @navGreenBorder; font-weight: 600; }
        #sanctuaryWardrobe #wardrobeUpload:hover { background: @navGreenHover; }
        #sanctuaryWardrobe #wardrobeWear { color: #ffffff; background: @greenButton; font-weight: 600; border: 0; }
        #sanctuaryWardrobe #wardrobeWear:hover { background: @greenButtonHover; }
        #sanctuaryWardrobe #wardrobeWear:disabled, #sanctuaryWardrobe #wardrobeUpload:disabled { background: @disabledPanel; color: @disabledText; }
    )"));
}
