/* SPDX-License-Identifier: GPL-3.0-or-later
 * JS8Call's own message code (third_party/js8call varicode.cpp, jsc*.cpp and decodedtext.cpp, built as they are), with no
 * window and no sound: the frames it makes of a text, and what it makes of the frames of others. Host only.
 *   msg_ref build SUB CALL GRID < TEXTS          a line a text: SUB|CALL|TEXT|frame:bits frame:bits ...
 *   msg_ref read < LINES                         such lines; prints "kept" or "dropped", the command, the text
 * read does what mainwindow.cpp does to the frames of one station: processDecodedLine puts a directed command that isn't
 * its message's last frame in a buffer and the data after it behind it; processBufferedActivity joins the data at the last
 * one, takes the checksum off and drops the message when it is wrong. Those lines are in the window's class, which can't
 * be built alone, so they are repeated here (v2.3.1, lines 4078-4106 and 8475-8517). Built by tools/js8/msg_ref.py. */
#include "varicode.h"
#include "decodedtext.h"
#include <QStringList>
#include <cstdio>
#include <iostream>
#include <string>

static void build(int sub, QString const &call, QString const &grid)
{
    std::string s;
    while (std::getline(std::cin, s)) {
        auto const text = QString::fromStdString(s);
        auto const frames = Varicode::buildMessageFrames(call, grid, "", text, false, false, sub, nullptr);
        std::printf("%d|%s|%s|", sub, qPrintable(call), s.c_str());
        for (int i = 0; i < frames.size(); i++) std::printf("%s%s:%d", i ? " " : "", qPrintable(frames[i].first), frames[i].second);
        std::printf("\n");
    }
}

static void read(QString const &line)
{
    auto const f = line.split('|');
    int const sub = f.at(0).toInt();
    QString cmd, message;
    bool buffered = false;
    for (auto const &w : f.last().split(' ', Qt::SkipEmptyParts)) {
        int const at = w.lastIndexOf(':'), bits = w.mid(at + 1).toInt();
        DecodedText const d(w.left(at), bits, sub);
        if (d.isDirectedMessage()) {
            cmd = d.directedMessage().at(2);
            buffered = Varicode::isCommandBuffered(cmd) && (bits & Varicode::JS8CallLast) != Varicode::JS8CallLast;
        } else if (!d.isCompound()) message.append(d.message());
    }
    bool valid = true;
    if (buffered) {
        message = Varicode::rstrip(message);
        int const size = Varicode::isCommandChecksumed(cmd);
        if (size == 32) {
            message = Varicode::lstrip(message);
            QString const checksum = message.right(6);
            message = message.left(message.length() - 7);
            valid = Varicode::checksum32Valid(checksum, message);
        } else if (size == 16) {
            message = Varicode::lstrip(message);
            QString const checksum = message.right(3);
            message = message.left(message.length() - 4);
            valid = Varicode::checksum16Valid(checksum, message);
        }
    }
    std::printf("%s|%s|%s\n", valid ? "kept" : "dropped", qPrintable(cmd), message.toUtf8().constData());
}

int main(int argc, char **argv)
{
    QString const how = argc > 1 ? argv[1] : "";
    if (how == "build" && argc == 5) { build(QString(argv[2]).toInt(), argv[3], argv[4]); return 0; }
    if (how != "read") { std::fprintf(stderr, "msg_ref build SUB CALL GRID | read\n"); return 2; }
    std::string s;
    while (std::getline(std::cin, s)) read(QString::fromStdString(s));
    return 0;
}
