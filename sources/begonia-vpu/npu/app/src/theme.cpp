// SPDX-License-Identifier: GPL-2.0
#include "theme.h"

#include <KColorSchemeManager>

static const char *const ids[] = { "", "BreezeDark", "BreezeLight" };

Theme::Theme(QObject *parent)
	: QObject(parent)
{
	KColorSchemeManager::instance();	// restores the saved choice
}

int Theme::mode() const
{
	const QString id = KColorSchemeManager::instance()->activeSchemeId();
	for (int i = 1; i < 3; i++)
		if (id == QLatin1String(ids[i]))
			return i;
	return System;
}

void Theme::setMode(int mode)
{
	if (mode < 0 || mode > 2 || mode == this->mode())
		return;
	KColorSchemeManager::instance()->activateSchemeId(QLatin1String(ids[mode]));
	Q_EMIT modeChanged();
}
