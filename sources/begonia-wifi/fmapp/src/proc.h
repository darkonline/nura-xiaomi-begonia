// SPDX-License-Identifier: GPL-2.0
// Helper programs (amixer, pw-link, pw-cli...) without blocking the window.
#pragma once
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <functional>

namespace Proc
{
// Run prog, then done(exit code, or -1 when it did not start or crashed;
// its standard output). Nothing is called if context goes first.
void run(QObject *context, const QString &prog, const QStringList &args,
	 std::function<void(int, const QByteArray &)> done = {});
// The child gets SIGTERM when this program dies, even by a crash: pw-cli
// would keep the FM source node, fm_tool the tuner, pw-loopback its stream.
void dieWithParent(QProcess *p);
// SIGTERM, wait up to ms, then SIGKILL.
void finish(QProcess *p, int ms = 2000);
}
