// flowtunes-make — makes tunes with no window and says where each one is, for
// scripts and for music players that want new tunes of their own.

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoopLocker>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QTimer>

#include <csignal>
#include <cstdio>
#include <memory>
#include <unistd.h>

#include "flow.h"
#include "genres.h"
#include "models.h"
#include "translator.h"

namespace {

// What it ends with. Anything else is 128 and the signal that ended it.
enum Code { Done = 0, Failed = 1, Usage = 2, NeedsYou = 3 };

int heard[2];
volatile std::sig_atomic_t told = 0;

// The first signal calls off the tune being made; a second, of any kind, ends it at once.
void hear(int signal) {
    if (told)
        _exit(128 + signal);
    told = 1;
    const char which = char(signal);
    [[maybe_unused]] const auto written = write(heard[1], &which, 1);
}

void say(const QString &why) { std::fprintf(stderr, "flowtunes-make: %s\n", qPrintable(why)); }

int refuse(Code code, const QString &why) {
    say(why);
    return code;
}

// Why the model can't make tunes until someone sees to it in the window,
// and empty when it can.
QString wanting(const Models &models) {
    const QString state = models.state(), name = models.name(), why = models.reason();
    if (state == "noEngine")
        return "omarchy-local-ai isn't installed";
    if (state == "none")
        return "No music model runs on this machine" + (why.isEmpty() ? QString() : ": " + why);
    if (state == "installable")
        return name + " isn't set up" + (why.isEmpty() ? QString() : ": " + why);
    if (state == "installing")
        return name + " is still being set up";
    if (state == "removing")
        return name + " is being removed";
    if (state == "blocked" && models.needGib() > 0 && models.freeGib() >= 0)
        return QString("%1 needs %2 GB of memory and %3 GB is free").arg(name).arg(models.needGib(), 0, 'f', 1).arg(models.freeGib(), 0, 'f', 1);
    if (state == "blocked")
        return "There isn't enough free memory for " + name;
    return {};
}

} // namespace

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    // The app's own, for the music model picked in it.
    app.setOrganizationName("flowtunes");
    app.setApplicationName("flowtunes");

    QCommandLineParser parser;
    parser.setApplicationDescription("Makes new tunes and prints the path of each one as it's saved.\n\n"
                                     "It ends with 0 once every tune is made, 1 when one couldn't be, 2 when it's asked wrong,\n"
                                     "and 3 when the music model needs you in Flowtunes first: to set it up, or to make room for it.");
    parser.addPositionalArgument("genre", "The genre's id or name.");
    const QCommandLineOption count({"n", "count"}, "Make this many tunes, one by default.", "number", "1");
    const QCommandLineOption lyrics({"l", "lyrics"}, "Tunes sung with lyrics, when the model sings.");
    const QCommandLineOption genres("genres", "List each genre's id, name and folder, with tabs between, and make nothing.");
    const QCommandLineOption check("check", "Say whether the music model can make tunes now, and make nothing.");
    const QCommandLineOption help({"h", "help"}, "Show this.");
    parser.addOptions({count, lyrics, genres, check, help});
    if (!parser.parse(app.arguments()))
        return refuse(Usage, parser.errorText());
    if (parser.isSet(help)) {
        std::fputs(qPrintable(parser.helpText()), stdout);
        return Done;
    }
    if (parser.isSet(genres)) {
        const QString music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
        for (const Genre &genre : Genres::all())
            std::printf("%s\t%s\t%s\n", qPrintable(genre.id), qPrintable(genre.name), qPrintable(music + "/" + genre.name));
        return Done;
    }

    const QStringList asked = parser.positionalArguments();
    QString wanted;
    if (asked.size() == 1)
        for (const Genre &genre : Genres::all())
            if (genre.id.compare(asked[0], Qt::CaseInsensitive) == 0 || genre.name.compare(asked[0], Qt::CaseInsensitive) == 0)
                wanted = genre.id;
    const int tunes = parser.value(count).toInt();
    if (!parser.isSet(check)) {
        if (asked.size() != 1)
            return refuse(Usage, "Name one genre: " + Genres::ids().join(", "));
        if (wanted.isEmpty())
            return refuse(Usage, QString("There's no genre %1: name one of %2").arg(asked[0], Genres::ids().join(", ")));
        if (tunes < 1)
            return refuse(Usage, "The number of tunes is 1 or more");
    }

    Models models;
    if (parser.isSet(check)) {
        const QString why = wanting(models);
        models.letGo();
        if (!why.isEmpty())
            return refuse(NeedsYou, why);
        std::printf("%s\n", qPrintable(models.name()));
        return Done;
    }

    Flow flow(&models);
    flow.setProperty("language", Translator::readLanguage(QDir::homePath() + "/.config/omarchy/language"));
    // A model that was stopped is stopped again after, and no other.
    const bool stopped = models.state() == "installed" || models.state() == "blocked";
    int code = Done;
    bool ending = false;
    // The app goes once nothing keeps it: neither this, nor a job being called off.
    auto busy = std::make_unique<QEventLoopLocker>();
    const auto end = [&](int with, const QString &why = {}) {
        if (ending)
            return;
        ending = true;
        code = with;
        if (!why.isEmpty())
            say(why);
        flow.stop();
        if (stopped)
            models.release(models.id());
        else
            models.letGo();
        QTimer::singleShot(0, &app, [&busy] { busy.reset(); });
    };

    if (pipe(heard) == 0) {
        auto *listening = new QSocketNotifier(heard[0], QSocketNotifier::Read, &app);
        QObject::connect(listening, &QSocketNotifier::activated, &app, [&end] {
            char signal = 0;
            if (read(heard[0], &signal, 1) == 1)
                end(128 + signal);
        });
        struct sigaction action = {};
        action.sa_handler = hear;
        action.sa_flags = SA_RESTART;
        for (const int signal : {SIGINT, SIGTERM, SIGHUP})
            sigaction(signal, &action, nullptr);
    }

    // Memory a program has just let go of is soon free, so a model that
    // doesn't fit is weighed once more before that's said.
    QTimer again;
    again.setSingleShot(true);
    again.setInterval(2000);
    bool weighed = false;
    const auto look = [&] {
        if (ending)
            return;
        if (!flow.error().isEmpty()) {
            end(Failed, flow.error());
        } else if (const QString why = wanting(models); !why.isEmpty() && !flow.composing()) {
            if (models.state() != "blocked" || weighed)
                end(NeedsYou, why);
            else if (!again.isActive())
                again.start();
        }
    };
    QObject::connect(&again, &QTimer::timeout, &app, [&] {
        weighed = true;
        models.checkMemory();
        look();
    });
    QObject::connect(&models, &Models::changed, &app, look);
    QObject::connect(&flow, &Flow::changed, &app, look);
    int left = tunes;
    QObject::connect(&flow, &Flow::made, &app, [&](const QString &path) {
        std::printf("%s\n", qPrintable(path));
        std::fflush(stdout);
        if (--left == 0)
            end(Done);
    });
    QTimer::singleShot(0, &app, [&] {
        flow.make(wanted, tunes, parser.isSet(lyrics));
        look();
    });
    app.exec();
    return code;
}
