// The Loot filter page: opens a real .filter file, shows how every item looks
// and sounds in it, edits items or whole groups in memory, and saves the result
// as a filter of its own. Filters it did not make are never written to.
#pragma once

#include "loot_filter.h"

#include <QColor>
#include <QHash>
#include <QMediaPlayer>
#include <QObject>
#include <QSet>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <vector>

class FilterStudio : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool open READ open NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QStringList files READ files NOTIFY changed)
    Q_PROPERTY(QStringList soundFiles READ soundFiles NOTIFY changed)
    Q_PROPERTY(QVariantMap totals READ totals NOTIFY changed)
    Q_PROPERTY(QVariantList drops READ drops NOTIFY changed)
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY changed)
    Q_PROPERTY(int index READ index WRITE setIndex NOTIFY changed)
    Q_PROPERTY(bool byValue READ byValue WRITE setByValue NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool edited READ edited NOTIFY changed)
    Q_PROPERTY(QString priceNote READ priceNote NOTIFY changed)
    Q_PROPERTY(bool pricesBusy READ pricesBusy NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    // The open filter was made by this app, so Save may update it.
    Q_PROPERTY(bool ours READ ours NOTIFY changed)
    // Numbers of the items that match the search; read itemRow(n) with `revision`.
    Q_PROPERTY(QList<int> shownItems READ shownItems NOTIFY itemsChanged)
    Q_PROPERTY(QStringList kinds READ kinds NOTIFY itemsChanged)
    Q_PROPERTY(int kind READ kind WRITE setKind NOTIFY itemsChanged)
    // 0 everything, 1 with a sound, 2 silent, 3 hidden, 4 with a look of its own
    Q_PROPERTY(int only READ only WRITE setOnly NOTIFY itemsChanged)
    // Most valuable first within each kind, instead of by name.
    Q_PROPERTY(bool byWorth READ byWorth WRITE setByWorth NOTIFY itemsChanged)
    Q_PROPERTY(int itemCount READ itemCount NOTIFY itemsChanged)
    Q_PROPERTY(int ticked READ ticked NOTIFY changed)
    // 0 Drops, 1 Groups, 2 Sounds, 3 New season, 4 Items. `selected` follows it.
    Q_PROPERTY(int view READ view WRITE setView NOTIFY changed)
    Q_PROPERTY(QString find READ find WRITE setFind NOTIFY rowsChanged)
    // Numbers of the rules that match `find`; read rule(n) with `revision`.
    Q_PROPERTY(QList<int> shownRules READ shownRules NOTIFY rowsChanged)
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(int rule READ rule WRITE setRule NOTIFY changed)
    Q_PROPERTY(QVariantList sounds READ sounds NOTIFY changed)
    Q_PROPERTY(QVariantList season READ season NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)

public:
    explicit FilterStudio(QObject* parent = nullptr);

    bool open() const { return !path_.isEmpty(); }
    QString name() const;
    QStringList files() const { return files_; }
    QStringList soundFiles() const { return soundFiles_; }
    QVariantMap totals() const;
    QVariantList drops() const { return drops_; }
    QVariantMap selected() const;
    int index() const { return index_; }
    void setIndex(int i);
    bool byValue() const { return byValue_; }
    void setByValue(bool on);
    bool canUndo() const { return !undo_.empty(); }
    bool edited() const { return edited_; }
    bool canRedo() const { return !redo_.empty(); }
    bool ours() const;
    QList<int> shownItems() const { return shownItems_; }
    QStringList kinds() const;
    int kind() const { return kind_; }
    void setKind(int k);
    int only() const { return only_; }
    void setOnly(int o);
    bool byWorth() const { return byWorth_; }
    void setByWorth(bool on);
    int itemCount() const { return static_cast<int>(items_.size()); }
    int ticked() const { return static_cast<int>(view_ == 1 ? ruleTicks_.size() : itemTicks_.size()); }
    QString priceNote() const;
    bool pricesBusy() const;
    QString message() const { return message_; }

    Q_INVOKABLE void openFile(const QString& name);
    Q_INVOKABLE void openPath(const QString& path);
    Q_INVOKABLE void rememberForUndo();  // call once before a drag
    Q_INVOKABLE void undo();
    Q_INVOKABLE void setVolume(int volume);
    Q_INVOKABLE void setSize(int size);
    Q_INVOKABLE void setBeam(const QString& color);
    Q_INVOKABLE void setSound(const QString& file);
    Q_INVOKABLE void setShown(bool shown);
    // which: "text", "background" or "border"
    Q_INVOKABLE void setColor(const QString& which, const QColor& color);
    // Gives one item of the selected rule its own rule and selects that.
    Q_INVOKABLE void giveOwnRule(const QString& item);
    Q_INVOKABLE QVariantMap ruleRow(int rule) const;
    Q_INVOKABLE void replaceSound(const QString& from, const QString& to);
    Q_INVOKABLE void setAllVolumes(int volume);
    Q_INVOKABLE void playFile(const QString& file, int volume = 300);
    // Puts the look of another filter in this folder onto the open one.
    Q_INVOKABLE void bringLook(const QString& from, bool sounds, bool colors, bool beams, bool visibility);
    Q_INVOKABLE void keepOneLook(bool first);
    Q_INVOKABLE void playSound();
    Q_INVOKABLE void updatePrices();
    Q_INVOKABLE void saveCopy();
    // Updates the open filter if this app made it, else saves a new one.
    Q_INVOKABLE void save();
    Q_INVOKABLE void redo();
    Q_INVOKABLE QVariantMap itemRow(int item) const;
    // Makes one item or group the only one that changes apply to.
    Q_INVOKABLE void choose(int n);
    Q_INVOKABLE void tick(int n);
    Q_INVOKABLE void tickShown(const QString& kind);  // every row shown, or those of one kind
    Q_INVOKABLE void untick();
    // Offers sounds from anywhere on the PC; returns the name of the first.
    Q_INVOKABLE QString addSounds(const QList<QUrl>& files);

    int view() const { return view_; }
    void setView(int v);
    QString find() const { return find_; }
    void setFind(const QString& text);
    QList<int> shownRules() const { return shownRules_; }
    int revision() const { return revision_; }
    int rule() const { return rule_; }
    void setRule(int r);
    QVariantList sounds() const;
    QVariantList season() const { return season_; }

signals:
    void itemsChanged();
    void rowsChanged();
    void changed();
    void messageChanged();

private:
    // One item in one kind of drop, with every rule there that names it.
    struct Entry {
        QString name;
        int kind = 0;
        std::vector<std::size_t> rules;
        std::size_t rule = 0;  // the one that decides how a single drop looks
    };
    struct Snapshot {
        loot::Filter filter;
        bool edited;
        QString suffix;
        QVariantList season;
    };
    void refresh();
    void refind();
    std::optional<std::size_t> target() const;
    void listItems();
    void refindItems();
    double worth(const Entry& e) const;
    QString itemKey(int n) const;
    QList<int> targetItems() const;
    int bringSounds() const;
    void rememberOurs(const QString& path);
    void reset(std::vector<Snapshot>& from, std::vector<Snapshot>& to, const QString& said);
    QVariantMap ruleLook(int rule) const;
    QString ruleTitle(std::size_t rule) const;
    QString ruleDetail(std::size_t rule) const;
    QString soundPath(const QString& file) const;
    void rebuildByValue();
    void say(const QString& text);
    double price(const QString& item) const;
    const loot::Filter& shownFilter() const { return byValue_ ? valued_ : filter_; }
    loot::Filter& active() { return byValue_ ? valued_ : filter_; }
    template <class F> void edit(F&& change);

    QString path_, message_;
    QString find_, suffix_;
    QStringList files_, soundFiles_;
    QHash<QString, QString> library_;  // sounds in subfolders, by file name
    QList<int> shownRules_;
    QVariantList season_;
    loot::Filter filter_, valued_;
    std::vector<Snapshot> undo_, redo_;
    std::vector<Entry> items_;
    QStringList kindNames_;
    QList<int> shownItems_;
    QSet<QString> itemTicks_;
    QSet<int> ruleTicks_;
    int item_ = 0, kind_ = 0, only_ = 0;
    std::vector<std::optional<std::size_t>> dropRules_;
    QVariantList drops_;
    int index_ = 0, view_ = 4, rule_ = 0, revision_ = 0;
    bool byWorth_ = false, byValue_ = false, edited_ = false;
    QMediaPlayer player_;
};
