// SPDX-License-Identifier: GPL-2.0
// Colour theme of the application: the system one, Breeze Dark or Breeze
// Light (KColorSchemeManager keeps the choice in the application's rc file).
#pragma once
#include <QObject>

class Theme : public QObject
{
	Q_OBJECT
	Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY modeChanged)
public:
	enum Mode { System = 0, Dark = 1, Light = 2 };
	Q_ENUM(Mode)
	explicit Theme(QObject *parent = nullptr);
	int mode() const;
	void setMode(int mode);
Q_SIGNALS:
	void modeChanged();
};
