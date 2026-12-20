// SPDX-License-Identifier: GPL-3.0-only
#include "SanctuaryWorkspace.h"
#include "SanctuaryAppearance.h"
#include "SanctuaryFeed.h"
#include "SanctuaryWordmark.h"
#include "ui/pages/BasePage.h"
#include <QButtonGroup>
#include <QFrame>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStyle>
#include <QVariantAnimation>
#include <QVBoxLayout>

static void initializeWorkspaceResources()
{
    Q_INIT_RESOURCE(sanctuary);
    Q_INIT_RESOURCE(flat);
}

namespace {
class PlayPageButton final : public QPushButton {
public:
    PlayPageButton(const QString& text, QWidget* parent) : QPushButton(text, parent)
    {
        m_rainbow.setDuration(4200);
        m_rainbow.setStartValue(0);
        m_rainbow.setEndValue(360);
        m_rainbow.setLoopCount(-1);
        connect(&m_rainbow, &QVariantAnimation::valueChanged, this, [this] { update(); });
    }

    void setReady(bool ready)
    {
        if (property("playReady") == QVariant(ready)) return;
        setProperty("playReady", ready);
        style()->unpolish(this);
        style()->polish(this);
        updateRainbow(underMouse());
    }

protected:
    bool event(QEvent* event) override
    {
        switch (event->type()) {
        case QEvent::Enter: updateRainbow(true); break;
        case QEvent::Leave:
        case QEvent::Hide: updateRainbow(false); break;
        case QEvent::EnabledChange: updateRainbow(underMouse()); break;
        default: break;
        }
        return QPushButton::event(event);
    }

    void paintEvent(QPaintEvent* event) override
    {
        if (m_rainbow.state() == QAbstractAnimation::Running) {
            const auto fill = QRectF(rect()).adjusted(1, 1, -1, -1);
            const int hue = m_rainbow.currentValue().toInt();
            const int lightness = SanctuaryAppearance::isDark() ? 63 : 217;
            QLinearGradient background(fill.topLeft(), fill.topRight());
            background.setColorAt(0, QColor::fromHsl(hue % 360, 186, lightness));
            background.setColorAt(1, QColor::fromHsl((hue + 72) % 360, 186, lightness));
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(background);
            painter.drawRoundedRect(fill, 4, 4);
        }
        // The transparent hover style draws the label and focus border over the fill.
        QPushButton::paintEvent(event);
    }

private:
    void updateRainbow(bool hovered)
    {
        if (hovered && isEnabled() && isVisible() && property("playReady").toBool()) {
            m_rainbow.start();
        } else {
            m_rainbow.stop();
        }
        update();
    }

    QVariantAnimation m_rainbow;
};
}

static QString navigationGroup(const QString& page)
{
    if (page == "home" || page == "wardrobe" || page == "news" || page == "map" || page == "wiki") return QStringLiteral("community");
    return QStringLiteral("game");
}

static QIcon sidebarIcon(const QString& name)
{
    return QIcon(QStringLiteral(":/icons/flat/scalable/%1.svg").arg(name));
}

static QIcon navigationIcon(BasePage* page)
{
    static const QHash<QString, QString> icons{
        {"home", "launch"}, {"news", "news"}, {"map", "worlds"}, {"wiki", "notes"},
        {"console", "log"}, {"version", "packages"}, {"mods", "loadermods"}, {"resourcepacks", "resourcepacks"},
        {"shaderpacks", "shaderpacks"}, {"notes", "rename"}, {"worlds", "minecraft"}, {"servers", "server"},
        {"screenshots", "screenshots"}, {"settings", "instance-settings"}, {"logs", "log"}, {"Other-Logs", "log"},
        {"launcher-settings", "settings"}, {"language-settings", "language"}, {"appearance-settings", "appearance"},
        {"java-settings", "java"}, {"minecraft-settings", "minecraft"}, {"accounts", "accounts"},
        {"apis", "packages"}, {"external-tools", "externaltools"}, {"proxy-settings", "proxy"},
    };
    const auto icon = icons.value(page->id());
    return icon.isEmpty() ? page->icon() : sidebarIcon(icon);
}

SanctuaryWorkspace::SanctuaryWorkspace(QWidget* parent, bool ownHeader)
    : QWidget(parent), m_navSelection(new QButtonGroup(this)), m_ownHeader(ownHeader)
{
    initializeWorkspaceResources();
    setObjectName("sanctuaryWorkspace");
    new SanctuaryAppearance::PaletteWatcher(this, [this] { applyAppearance(); });
    auto* body = new QHBoxLayout(this);
    body->setContentsMargins(22, ownHeader ? 18 : 6, 22, 18);
    body->setSpacing(ColumnSpacing);
    auto* sidebar = new QVBoxLayout;
    if (ownHeader) {
        auto* wordmark = new SanctuaryWordmark(this, SidebarWidth - SidebarRightInset);
        wordmark->setObjectName("workspaceWordmark");
        sidebar->addWidget(wordmark, 0, Qt::AlignLeft | Qt::AlignTop);
    }
    auto* navScroll = new QScrollArea(this);
    navScroll->setWidgetResizable(true);
    navScroll->setFixedWidth(SidebarWidth);
    auto* nav = new QWidget(navScroll);
    m_navLayout = new QVBoxLayout(nav);
    m_navLayout->setContentsMargins(0, 10, SidebarRightInset, 0);
    m_navLayout->setSpacing(2);
    m_navLayout->addStretch();
    navScroll->setWidget(nav);
    sidebar->addWidget(navScroll, 1);
    body->addLayout(sidebar);
    auto* right = new QVBoxLayout;
    m_toolbar = new QWidget(this);
    auto* header = new QHBoxLayout(m_toolbar);
    header->setContentsMargins(0, 0, 0, 0);
    m_title = new QLabel(m_toolbar);
    m_title->setObjectName("workspaceTitle");
    header->addWidget(m_title);
    header->addStretch();
    m_home = new QPushButton(m_toolbar);
    m_home->setObjectName("workspaceHome");
    header->addWidget(m_home);
    m_save = new QPushButton(m_toolbar);
    m_save->setObjectName("workspaceSave");
    header->addWidget(m_save);
    right->addWidget(m_toolbar);
    m_feedback = new QLabel(this);
    m_feedback->setObjectName("workspaceFeedback");
    m_feedback->setWordWrap(true);
    m_feedback->hide();
    right->addWidget(m_feedback);
    m_stack = new QStackedWidget(this);
    right->addWidget(m_stack, 1);
    body->addLayout(right, 1);
    connect(m_home, &QPushButton::clicked, this, [this] { requestClose(); });
    connect(m_save, &QPushButton::clicked, this, [this] { if (saveAll()) emit settingsApplied(); });
    setFrench(true);
}

void SanctuaryWorkspace::applyAppearance()
{
    SanctuaryAppearance::apply(this, QStringLiteral(R"(
        #sanctuaryWorkspace, #sanctuaryWorkspace QWidget { background: @surface; color: @text; font-size: 13px; }
        #sanctuaryWorkspace QLabel { background: transparent; border: none; }
        #sanctuaryWorkspace QLabel#workspaceTitle { font-size: 23px; font-weight: 600; }
        #sanctuaryWorkspace QLabel#workspaceFeedback { color: @errorText; }
        #sanctuaryWorkspace QPushButton, #sanctuaryWorkspace QToolButton { border: 1px solid @border; border-radius: 4px; padding: 5px 10px; background: @panel; }
        #sanctuaryWorkspace QPushButton:hover, #sanctuaryWorkspace QToolButton:hover { background: @hover; }
        #sanctuaryWorkspace QPushButton:focus { border: 2px solid @link; }
        #sanctuaryWorkspace QPushButton:disabled { color: @disabledText; }
        #sanctuaryWorkspace QPushButton[nav="true"] { border: none; text-align: left; background: transparent; min-height: 23px; }
        #sanctuaryWorkspace QPushButton[nav="true"]:checked { color: @greenText; background: @greenPanel; font-weight: 600; }
        #sanctuaryWorkspace QFrame[navGroup] { border: 1px solid @border; border-radius: 7px; }
        #sanctuaryWorkspace QFrame[navGroup="community"] { border-color: @navCommunityBorder; }
        #sanctuaryWorkspace QPushButton[navGroup] {
            border: 1px solid transparent; border-radius: 4px; min-height: 21px; padding: 4px 8px;
        }
        #sanctuaryWorkspace QPushButton[navGroup]:focus { border-color: @link; }
        #sanctuaryWorkspace QPushButton[navGroup="community"]:checked,
        #sanctuaryWorkspace QPushButton[navGroup="game"]:checked { background: @panel; color: @text; }
        #sanctuaryWorkspace QPushButton[navGroup="community"]:hover { background: @selected; }
        #sanctuaryWorkspace QPushButton[navGroup="game"]:hover { background: @navGameHover; }
        #sanctuaryWorkspace QPushButton#nav-home[playReady="true"]:hover { background: transparent; }
        #sanctuaryWorkspace QPushButton#nav-home[playReady="false"] { background: @disabledPanel; color: @muted; }
        #sanctuaryWorkspace QPushButton[progress="complete"] { background: @greenPanel; color: @greenText; font-weight: 600; }
        #sanctuaryWorkspace QPushButton[progress="complete"]:hover { background: @navGreenHover; }
        #sanctuaryWorkspace QPushButton[navGroup="connection"] { text-align: left; border-radius: 7px; padding: 6px 12px; }
        #sanctuaryWorkspace QPushButton[navGroup="connection"][progress="complete"],
        #sanctuaryWorkspace QPushButton[navGroup="connection"][progress="update"] { text-align: center; }
        #sanctuaryWorkspace QPushButton[navGroup="connection"]::menu-indicator { image: none; width: 0px; }
        #sanctuaryWorkspace QPushButton[progress="complete"] { border-color: @navGreenBorder; }
        #sanctuaryWorkspace QPushButton[progress="start"] { border-color: @navErrorBorder; }
        #sanctuaryWorkspace QPushButton[progress="partial"],
        #sanctuaryWorkspace QPushButton[progress="update"] { border-color: @navPendingBorder; }
        #sanctuaryWorkspace QPushButton[progress="start"] { background: @errorPanel; color: @errorText; font-weight: 600; }
        #sanctuaryWorkspace QPushButton[progress="start"]:hover { background: @navErrorHover; }
        #sanctuaryWorkspace QPushButton[progress="partial"],
        #sanctuaryWorkspace QPushButton[progress="update"] { background: @alertRow; color: @alertText; font-weight: 600; }
        #sanctuaryWorkspace QPushButton[progress="partial"]:hover,
        #sanctuaryWorkspace QPushButton[progress="update"]:hover { background: @alertPanel; }
        #sanctuaryWorkspace QPushButton[navGroup]:disabled { color: @disabledText; }
        #sanctuaryWorkspace QPushButton[navGroup="connection"]:focus { border-color: @link; }
        #sanctuaryWorkspace QLineEdit, #sanctuaryWorkspace QTextEdit, #sanctuaryWorkspace QPlainTextEdit, #sanctuaryWorkspace QComboBox, #sanctuaryWorkspace QSpinBox { border: 1px solid @border; border-radius: 4px; padding: 4px; background: @surface; color: @text; }
        #sanctuaryWorkspace QTreeView, #sanctuaryWorkspace QListView, #sanctuaryWorkspace QTableView { background: @surface; alternate-background-color: @panel; border: 1px solid @border; selection-background-color: @selected; selection-color: @text; }
        #sanctuaryWorkspace QHeaderView::section { background: @panel; color: @muted; border: none; border-bottom: 1px solid @border; padding: 5px; }
        #sanctuaryWorkspace QScrollArea { border: none; }
        #sanctuaryWorkspace QGroupBox { border: 1px solid @border; border-radius: 4px; margin-top: 12px; padding-top: 12px; }
        #sanctuaryWorkspace QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; }
    )"));
}

SanctuaryWorkspace::~SanctuaryWorkspace()
{
    if (m_current) m_current->closed();
}

QString SanctuaryWorkspace::name(BasePage* page) const
{
    const QHash<QString, QPair<QString, QString>> names{
        {"home", {"Jouer", "Play"}}, {"wardrobe", {"Garde-robe", "Wardrobe"}}, {"news", {"Actualités", "News"}},
        {"console", {"Journaux du jeu", "Game logs"}}, {"version", {"Versions", "Versions"}},
        {"mods", {"Mods", "Mods"}}, {"resourcepacks", {"Packs de ressources", "Resource packs"}},
        {"shaderpacks", {"Packs de shaders", "Shader packs"}}, {"screenshots", {"Captures d'écran", "Screenshots"}},
        {"worlds", {"Mondes", "Worlds"}}, {"servers", {"Serveurs", "Servers"}},
        {"settings", {"Réglages du jeu", "Game settings"}}, {"notes", {"Notes", "Notes"}},
        {"logs", {"Autres journaux", "Other logs"}}, {"Other-Logs", {"Autres journaux", "Other logs"}},
        {"launcher-settings", {"Général", "General"}}, {"language-settings", {"Langue", "Language"}},
        {"appearance-settings", {"Apparence", "Appearance"}}, {"java-settings", {"Java et mémoire", "Java and memory"}},
        {"minecraft-settings", {"Minecraft", "Minecraft"}}, {"accounts", {"Comptes Microsoft", "Microsoft accounts"}},
        {"apis", {"Services de contenu", "Content services"}}, {"external-tools", {"Outils externes", "External tools"}},
        {"proxy-settings", {"Réseau", "Network"}}};
    if (names.contains(page->id())) return m_french ? names[page->id()].first : names[page->id()].second;
    return page->displayName();
}

void SanctuaryWorkspace::setPages(const QList<BasePage*>& pages, bool global)
{
    Q_ASSERT(m_pages.isEmpty()); // Each workspace owns a single fixed set of pages and one instance.
    m_global = global;
    if (!m_global) {
        m_navLayout->setSpacing(10);
        for (const QString& group : {QStringLiteral("community"), QStringLiteral("game")}) {
            auto* frame = new QFrame(m_navLayout->parentWidget());
            frame->setObjectName(group + "Group");
            frame->setProperty("navGroup", group);
            auto* layout = new QVBoxLayout(frame);
            layout->setContentsMargins(4, 4, 4, 4);
            layout->setSpacing(1);
            m_navGroups.insert(group, layout);
            m_navLayout->insertWidget(m_navLayout->count() - 1, frame);
        }
    }
    appendPages(pages);
}

void SanctuaryWorkspace::setConnectionButton(QPushButton* button)
{
    button->setProperty("navGroup", "connection");
    m_navLayout->insertWidget(0, button);
}

void SanctuaryWorkspace::setPlayReady(bool ready)
{
    if (auto* button = static_cast<PlayPageButton*>(m_navigation.value("home"))) button->setReady(ready);
}

void SanctuaryWorkspace::appendPages(const QList<BasePage*>& pages)
{
    for (auto* page : pages) {
        if (getPage(page->id())) continue;
        m_pages.append(page);
        auto* widget = dynamic_cast<QWidget*>(page);
        Q_ASSERT(widget);
        page->setParentContainer(this);
        m_stack->addWidget(widget);
        const auto label = name(page);
        QPushButton* nav = page->id() == "home" ? new PlayPageButton(label, this) : new QPushButton(label, this);
        nav->setObjectName("nav-" + page->id());
        nav->setIcon(navigationIcon(page));
        nav->setIconSize({16, 16});
        nav->setProperty("nav", true);
        nav->setCheckable(true);
        m_navSelection->addButton(nav);
        m_navigation.insert(page->id(), nav);
        const auto group = navigationGroup(page->id());
        if (auto* layout = m_navGroups.value(group)) {
            nav->setProperty("navGroup", group);
            layout->addWidget(nav);
        } else {
            m_navLayout->insertWidget(m_navLayout->count() - 1, nav);
        }
        connect(nav, &QPushButton::toggled, this, [this, page](bool checked) { if (checked) selectPage(page->id()); });
        page->updateExtraInfo = [this, page](const QString&, const QString& info) {
            if (m_current == page) updateTitle(name(page) + info);
        };
    }
    refreshContainer();
    setFrench(m_french);
}

void SanctuaryWorkspace::setFrench(bool french)
{
    m_french = french;
    m_home->setText(french ? "Accueil" : "Home");
    m_save->setText(french ? "Enregistrer" : "Save");
    for (auto* page : m_pages) {
        if (auto* site = dynamic_cast<SanctuarySitePage*>(page)) site->setFrench(french);
        m_navigation.value(page->id())->setText(name(page));
    }
    if (m_current) updateTitle(name(m_current));
    updateToolbar();
}

QString SanctuaryWorkspace::currentTitle() const
{
    return m_title->text();
}

void SanctuaryWorkspace::updateTitle(const QString& title)
{
    if (m_title->text() == title) return;
    m_title->setText(title);
    emit titleChanged();
}

void SanctuaryWorkspace::updateToolbar()
{
    const auto id = m_current ? m_current->id() : QString();
    const bool contentTitle = id == "home" || id == "setup";
    m_title->setVisible(m_ownHeader && !contentTitle);
    m_home->setVisible(m_global || !getPage("home"));
    m_save->setVisible(!contentTitle && id != "wardrobe" && id != "news" && id != "map" && id != "wiki");
    m_toolbar->setVisible(!contentTitle && (!m_title->isHidden() || !m_home->isHidden() || !m_save->isHidden()));
}

BasePage* SanctuaryWorkspace::getPage(QString id)
{
    for (auto* page : m_pages) if (page->id() == id) return page;
    return nullptr;
}

bool SanctuaryWorkspace::selectPage(QString id)
{
    auto* next = getPage(id);
    if (!next || !next->shouldDisplay() || !m_navigation.value(id)->isEnabled()) return false;
    if (m_current == next) return true;
    if (m_current && m_current != next) {
        if (!m_current->apply()) {
            m_navigation.value(next->id())->setChecked(false);
            m_navigation.value(m_current->id())->setChecked(true);
            return false;
        }
        m_current->closed();
    }
    m_current = next;
    m_visited.insert(next);
    m_stack->setCurrentWidget(dynamic_cast<QWidget*>(next));
    for (auto it = m_navigation.begin(); it != m_navigation.end(); ++it) it.value()->setChecked(it.key() == id);
    updateTitle(name(next));
    updateToolbar();
    m_feedback->clear();
    m_feedback->hide();
    next->opened();
    return true;
}

void SanctuaryWorkspace::refreshContainer()
{
    BasePage* first = nullptr;
    for (auto* page : m_pages) {
        const bool visible = page->shouldDisplay();
        m_navigation.value(page->id())->setVisible(visible);
        if (!first && visible) first = page;
    }
    for (auto* layout : m_navGroups) {
        bool visible = false;
        for (int i = 0; i < layout->count(); ++i)
            visible |= !layout->itemAt(i)->widget()->isHidden();
        layout->parentWidget()->setVisible(visible);
    }
    if ((!m_current || !m_current->shouldDisplay()) && first) selectPage(first->id());
}

bool SanctuaryWorkspace::saveAll()
{
    // Unvisited native settings pages can contain fallback defaults (e.g. a
    // language catalogue still downloading). Do not overwrite saved preferences.
    for (auto* page : m_pages) if (m_visited.contains(page) && !page->apply()) {
        selectPage(page->id());
        m_feedback->setText(m_french ? "Vérifiez les réglages de cette page." : "Check the settings on this page.");
        m_feedback->show();
        return false;
    }
    m_feedback->clear();
    m_feedback->hide();
    return true;
}

bool SanctuaryWorkspace::requestClose()
{
    if (!saveAll()) return false;
    if (m_global) emit settingsApplied();
    emit homeRequested();
    return true;
}

void SanctuaryWorkspace::setGameBusy(bool synchronizing, bool running)
{
    m_save->setEnabled(!synchronizing && !running);
    for (auto* page : m_pages) {
        if (page->id() != "home" && page->id() != "news" && page->id() != "setup" && page->id() != "wardrobe") {
            // The embedded site pages do not edit the running instance.
            const bool readOnly = QStringList{"map", "wiki", "console", "logs", "screenshots"}.contains(page->id());
            const bool enabled = !synchronizing && (!running || readOnly);
            dynamic_cast<QWidget*>(page)->setEnabled(enabled);
            m_navigation.value(page->id())->setEnabled(enabled);
        }
    }
}
