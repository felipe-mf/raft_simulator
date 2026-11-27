#ifndef NODESTORAGE_H
#define NODESTORAGE_H

#include "core/raftnode.h"

#include <QJsonObject>
#include <QString>

#include <optional>

class NodeStorage
{
public:
    void setDirectory(const QString &directory);
    QString directory() const { return m_directory; }
    bool isEnabled() const { return !m_directory.isEmpty(); }

    QString filePath(int id) const;
    bool save(int id, const PersistentState &state) const;
    std::optional<PersistentState> load(int id) const;
    void clear() const;

    static QJsonObject toJson(const PersistentState &state);
    static std::optional<PersistentState> fromJson(const QJsonObject &json);

private:
    QString m_directory;
};

#endif // NODESTORAGE_H
