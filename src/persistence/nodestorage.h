#ifndef NODESTORAGE_H
#define NODESTORAGE_H

#include "core/raftnode.h"

#include <QString>

class NodeStorage
{
public:
    void setDirectory(const QString &directory);
    QString directory() const { return m_directory; }
    bool isEnabled() const { return !m_directory.isEmpty(); }

    QString filePath(int id) const;
    bool save(int id, const PersistentState &state) const;
    bool load(int id, PersistentState &state) const;
    void clear() const;

private:
    QString m_directory;
};

#endif // NODESTORAGE_H
