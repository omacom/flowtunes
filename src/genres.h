#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

class QRandomGenerator;

// What Flowtunes plays: each genre is a description of its sound and a
// handful of turns it can take, so one tune differs from the next while the
// genre stays itself. `name` is what its folder of tunes is called; the
// window shows its translation where one exists.
struct Genre {
    QString id;
    QString name;
    QString sound;
    // The same genre as a song someone sings.
    QString song;
    QStringList turns;
    // What its instrumental tunes are named from: one of each.
    QStringList moods;
    QStringList things;
};

namespace Genres {

// Where the user's genres file is: $XDG_CONFIG_HOME/flowtunes/genres.json.
QString configPath();

// Loads the user's genres. On first run the shipped defaults are written
// there. Returns false and describes the problem in `error` when the file
// can't be read or isn't valid.
bool load(QString *error = nullptr);

// Replaces the genres with the ones in `json`. Used by load and the tests;
// the previous list stays in place when the document is invalid.
bool parse(const QByteArray &json, QString *error = nullptr);

const QList<Genre> &all();
QStringList ids();
bool has(const QString &id);
QString name(const QString &id);
// The genre id `flowtunes <genre>` asked for: an exact id first, then a
// name, so a custom name can't redirect an existing id. Empty when neither
// matches.
QString resolve(const QString &wanted);
// What the music model is asked for: the genre's sound with two of its
// turns, without a voice, or with lyrics as a song of the genre with one.
QString caption(const QString &id, QRandomGenerator &random, bool lyrics = false);
// A name for a tune nobody sings in: a mood of the genre and a thing of it,
// "Dusty Notebook". They're English, as tunes' names often are anywhere.
QString title(const QString &id, QRandomGenerator &random);

} // namespace Genres
