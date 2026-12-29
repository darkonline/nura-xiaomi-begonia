// SPDX-License-Identifier: GPL-2.0
#include "proc.h"

#include <csignal>
#include <sys/prctl.h>

namespace Proc
{

void run(QObject *context, const QString &prog, const QStringList &args,
	 std::function<void(int, const QByteArray &)> done)
{
	auto *p = new QProcess(context);
	p->setProgram(prog);
	p->setArguments(args);
	p->setStandardErrorFile(QProcess::nullDevice());
	QObject::connect(p, &QProcess::finished, p, [p, done](int code, QProcess::ExitStatus st) {
		if (done)
			done(st == QProcess::NormalExit ? code : -1, p->readAllStandardOutput());
		p->deleteLater();
	});
	QObject::connect(p, &QProcess::errorOccurred, p, [p, done](QProcess::ProcessError e) {
		if (e != QProcess::FailedToStart)
			return;		// finished() follows
		if (done)
			done(-1, {});
		p->deleteLater();
	});
	p->start();
}

void dieWithParent(QProcess *p)
{
	p->setChildProcessModifier([] { ::prctl(PR_SET_PDEATHSIG, SIGTERM); });
}

void finish(QProcess *p, int ms)
{
	if (!p || p->state() == QProcess::NotRunning)
		return;
	p->terminate();
	if (!p->waitForFinished(ms)) {
		p->kill();
		p->waitForFinished(1000);
	}
}

} // namespace Proc
