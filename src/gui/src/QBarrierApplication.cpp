/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) 2012-2016 Symless Ltd.
 * Copyright (C) 2008 Volker Lanz (vl@fidra.de)
 *
 * This package is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * found in the file LICENSE that should have accompanied this file.
 *
 * This package is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "QBarrierApplication.h"
#include "MainWindow.h"

#include <QtCore>
#include <QtGui>

QBarrierApplication* QBarrierApplication::s_Instance = NULL;

QBarrierApplication::QBarrierApplication(int& argc, char** argv) :
    QApplication(argc, argv),
    m_Translator(NULL)
{
    s_Instance = this;
}

QBarrierApplication::~QBarrierApplication()
{
    delete m_Translator;
}

void QBarrierApplication::commitData(QSessionManager&)
{
    for (QWidget* widget : topLevelWidgets()) {
        MainWindow* mainWindow = qobject_cast<MainWindow*>(widget);
        if (mainWindow)
            mainWindow->saveSettings();
    }
}

QBarrierApplication* QBarrierApplication::getInstance()
{
    return s_Instance;
}

void QBarrierApplication::switchTranslator(QString lang)
{
    if (m_Translator != NULL)
    {
        removeTranslator(m_Translator);
        delete m_Translator;
        m_Translator = NULL;
    }

    QString normalized = lang.trimmed();
    normalized.replace('_', '-');

    QString resourcePath = ":/res/lang/gui_" + normalized + ".qm";
    if (!QResource(resourcePath).isValid() && normalized.contains('-')) {
        const QString baseLang = normalized.section('-', 0, 0);
        const QString fallbackPath = ":/res/lang/gui_" + baseLang + ".qm";
        if (QResource(fallbackPath).isValid()) {
            resourcePath = fallbackPath;
        }
    }

    QResource locale(resourcePath);
    m_Translator = new QTranslator();
    if (locale.isValid()) {
        m_Translator->load(locale.data(), locale.size());
    }
    installTranslator(m_Translator);
}

void QBarrierApplication::setTranslator(QTranslator* translator)
{
    m_Translator = translator;
    installTranslator(m_Translator);
}
