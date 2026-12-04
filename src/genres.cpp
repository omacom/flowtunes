#include "genres.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QDebug>

namespace {

QList<Genre> genres;

void setError(QString *error, const QString &text) {
    if (error)
        *error = text;
}

QString stringValue(const QJsonObject &object, const char *key) {
    return object.value(QLatin1String(key)).toString().trimmed();
}

// An optional list; an empty or absent one falls back to the genre's own
// defaults, so a minimal entry still gets titles and varied captions.
bool listValue(const QJsonObject &object, const char *key, const QStringList &fallback, QStringList *list,
               const QString &where, QString *error) {
    const QJsonValue value = object.value(QLatin1String(key));
    if (value.isUndefined() || value.isNull()) {
        *list = fallback;
        return true;
    }
    if (!value.isArray()) {
        setError(error, where + "." + QLatin1String(key) + " must be an array of strings");
        return false;
    }
    QStringList found;
    for (const QJsonValue &item : value.toArray()) {
        if (!item.isString() || item.toString().trimmed().isEmpty()) {
            setError(error, where + "." + QLatin1String(key) + " must contain only non-empty strings");
            return false;
        }
        found << item.toString().trimmed();
    }
    *list = found.isEmpty() ? fallback : found;
    return true;
}

bool parseGenre(const QJsonObject &object, int index, QSet<QString> *ids, QSet<QString> *names, Genre *genre,
                QString *error) {
    const QString where = QStringLiteral("genres[%1]").arg(index);

    genre->id = stringValue(object, "id");
    if (genre->id.isEmpty()) {
        setError(error, where + ".id is required");
        return false;
    }
    static const QRegularExpression idPattern(QStringLiteral("^[a-z0-9][a-z0-9-]*$"));
    if (!idPattern.match(genre->id).hasMatch()) {
        setError(error, where + ".id must be lowercase letters, digits and hyphens");
        return false;
    }
    if (ids->contains(genre->id)) {
        setError(error, where + ".id '" + genre->id + "' is used twice");
        return false;
    }
    ids->insert(genre->id);

    genre->name = stringValue(object, "name");
    if (genre->name.isEmpty()) {
        setError(error, where + ".name is required");
        return false;
    }
    if (genre->name.contains('/') || genre->name.contains('\\')) {
        setError(error, where + ".name must not contain a slash");
        return false;
    }
    static const QRegularExpression controlCharacters(QStringLiteral("[\\x00-\\x1f\\x7f]"));
    if (controlCharacters.match(genre->name).hasMatch()) {
        setError(error, where + ".name must not contain control characters");
        return false;
    }
    if (genre->name == "." || genre->name == "..") {
        setError(error, where + ".name must be a folder name");
        return false;
    }
    if (names->contains(genre->name)) {
        setError(error, where + ".name '" + genre->name + "' is used twice");
        return false;
    }
    names->insert(genre->name);

    genre->sound = stringValue(object, "sound");
    if (genre->sound.isEmpty()) {
        setError(error, where + ".sound is required");
        return false;
    }

    const QJsonValue song = object.value("song");
    if (!song.isUndefined() && !song.isNull() && !song.isString()) {
        setError(error, where + ".song must be a string");
        return false;
    }
    genre->song = song.toString().trimmed();
    if (genre->song.isEmpty())
        genre->song = genre->sound + ", with vocals";

    if (!listValue(object, "turns", {}, &genre->turns, where, error))
        return false;
    if (genre->turns.size() < 2) {
        setError(error, where + ".turns needs at least 2 entries");
        return false;
    }

    if (!listValue(object, "moods", {genre->name}, &genre->moods, where, error))
        return false;
    if (!listValue(object, "things", {"Song"}, &genre->things, where, error))
        return false;

    return true;
}

} // namespace

namespace Genres {

QString configPath() {
    QString directory = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (directory.isEmpty())
        directory = QDir::homePath() + "/.config";
    return directory + "/flowtunes/genres.json";
}

bool parse(const QByteArray &json, QString *error) {
    QJsonParseError jsonError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &jsonError);
    if (jsonError.error != QJsonParseError::NoError) {
        setError(error, QStringLiteral("not valid JSON: %1 (at byte %2)").arg(jsonError.errorString()).arg(jsonError.offset));
        return false;
    }
    if (!document.isObject()) {
        setError(error, "the top level must be an object");
        return false;
    }

    const QJsonValue genresValue = document.object().value("genres");
    if (!genresValue.isArray()) {
        setError(error, "genres must be an array");
        return false;
    }
    const QJsonArray array = genresValue.toArray();
    if (array.isEmpty()) {
        setError(error, "genres needs at least one entry");
        return false;
    }

    QList<Genre> loaded;
    QSet<QString> ids;
    QSet<QString> names;
    for (int i = 0; i < array.size(); ++i) {
        if (!array.at(i).isObject()) {
            setError(error, QStringLiteral("genres[%1] must be an object").arg(i));
            return false;
        }
        Genre genre;
        if (!parseGenre(array.at(i).toObject(), i, &ids, &names, &genre, error))
            return false;
        loaded << genre;
    }

    genres = std::move(loaded);
    if (error)
        error->clear();
    return true;
}

bool load(QString *error) {
    const QString path = configPath();
    QFile user(path);
    if (user.exists()) {
        if (!user.open(QIODevice::ReadOnly)) {
            setError(error, QStringLiteral("can't read %1: %2").arg(path, user.errorString()));
            return false;
        }
        QString problem;
        if (!parse(user.readAll(), &problem)) {
            setError(error, path + ": " + problem);
            return false;
        }
        return true;
    }

    QFile shipped(QStringLiteral(":/genres.json"));
    if (!shipped.open(QIODevice::ReadOnly)) {
        setError(error, "the shipped genres file is missing");
        return false;
    }
    const QByteArray json = shipped.readAll();
    QString problem;
    if (!parse(json, &problem)) {
        setError(error, "the shipped genres file is invalid: " + problem);
        return false;
    }

    // First run: leave the list where the user can edit it. A failure to
    // write it doesn't stop the app from playing the shipped genres.
    const QString directory = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(directory)) {
        qWarning().noquote() << "Could not create" << directory;
        return true;
    }
    QSaveFile seed(path);
    if (!seed.open(QIODevice::WriteOnly) || seed.write(json) != json.size() || !seed.commit())
        qWarning().noquote() << "Could not write" << path << ":" << seed.errorString();
    return true;
}

const QList<Genre> &all() {
    return genres;
}

QStringList ids() {
    QStringList found;
    for (const Genre &genre : all())
        found << genre.id;
    return found;
}

bool has(const QString &id) { return ids().contains(id); }

QString name(const QString &id) {
    for (const Genre &genre : all())
        if (genre.id == id)
            return genre.name;
    return {};
}

QString resolve(const QString &wanted) {
    for (const Genre &genre : all())
        if (genre.id.compare(wanted, Qt::CaseInsensitive) == 0)
            return genre.id;
    for (const Genre &genre : all())
        if (genre.name.compare(wanted, Qt::CaseInsensitive) == 0)
            return genre.id;
    return {};
}

QString caption(const QString &id, QRandomGenerator &random, bool lyrics) {
    for (const Genre &genre : all()) {
        if (genre.id != id)
            continue;
        const int first = random.bounded(genre.turns.size());
        // Any turn but the first one again.
        const int second = (first + 1 + random.bounded(genre.turns.size() - 1)) % genre.turns.size();
        if (lyrics)
            return QString("%1, %2, %3").arg(genre.song, genre.turns[first], genre.turns[second]);
        return QString("%1, %2, %3, instrumental").arg(genre.sound, genre.turns[first], genre.turns[second]);
    }
    return {};
}

QString title(const QString &id, QRandomGenerator &random) {
    for (const Genre &genre : all())
        if (genre.id == id)
            return genre.moods[random.bounded(genre.moods.size())] + " " + genre.things[random.bounded(genre.things.size())];
    return {};
}

} // namespace Genres
