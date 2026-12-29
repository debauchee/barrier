/*
* barrier -- mouse and keyboard sharing utility
* Copyright (C) 2018 Debauchee Open Source Group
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

#include "LogWindow.h"

#include <QCloseEvent>
#include <QDateTime>
#include <QHideEvent>
#include <QKeySequence>
#include <QSettings>
#include <QShortcut>
#include <QTextCursor>
#include <QTextDocument>

static QString getTimeStamp()
{
    QDateTime current = QDateTime::currentDateTime();
    return '[' + current.toString(Qt::ISODate) + ']';
}

LogWindow::LogWindow(QWidget *parent) :
    QDialog(parent)
{
    // explicitly unset DeleteOnClose so the log window can be show and hidden
    // repeatedly until Barrier is finished
    setAttribute(Qt::WA_DeleteOnClose, false);
    setupUi(this);

    connect(m_pLineEditSearch, &QLineEdit::textChanged, this, &LogWindow::onSearchTextChanged);
    connect(m_pLineEditSearch, &QLineEdit::returnPressed, this, &LogWindow::findNext);
    connect(m_pButtonFindNext, &QPushButton::clicked, this, &LogWindow::findNext);
    connect(m_pButtonFindPrev, &QPushButton::clicked, this, &LogWindow::findPrevious);

    auto* findShortcut = new QShortcut(QKeySequence::Find, this);
    connect(findShortcut, &QShortcut::activated, this, &LogWindow::focusSearchBar);

    QSettings settings;
    const QByteArray geometry = settings.value("logWindowGeometry").toByteArray();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }
}

void LogWindow::saveWindowGeometry() const
{
    QSettings settings;
    settings.setValue("logWindowGeometry", saveGeometry());
}

void LogWindow::closeEvent(QCloseEvent* event)
{
    saveWindowGeometry();
    QDialog::closeEvent(event);
}

void LogWindow::hideEvent(QHideEvent* event)
{
    saveWindowGeometry();
    QDialog::hideEvent(event);
}

void LogWindow::startNewInstance()
{
    // put a space between last log output and new instance.
    if (!m_pLogOutput->toPlainText().isEmpty())
        appendRaw("");
}

void LogWindow::appendInfo(const QString& text)
{
    appendRaw(getTimeStamp() + " INFO: " + text);
}

void LogWindow::appendDebug(const QString& text)
{
    appendRaw(getTimeStamp() + " DEBUG: " + text);
}

void LogWindow::appendError(const QString& text)
{
    appendRaw(getTimeStamp() + " ERROR: " + text);
}

void LogWindow::appendRaw(const QString& text)
{
    m_pLogOutput->append(text);
}

void LogWindow::on_m_pButtonHide_clicked()
{
    hide();
}

void LogWindow::on_m_pButtonClearLog_clicked()
{
    m_pLogOutput->clear();
    updateSearchStatus(m_pLineEditSearch->text());
}

void LogWindow::focusSearchBar()
{
    m_pLineEditSearch->setFocus();
    m_pLineEditSearch->selectAll();
}

void LogWindow::onSearchTextChanged(const QString& text)
{
    const bool hasQuery = !text.isEmpty();
    m_pButtonFindNext->setEnabled(hasQuery);
    m_pButtonFindPrev->setEnabled(hasQuery);

    if (!hasQuery) {
        m_pLabelSearchStatus->clear();
        QTextCursor cursor = m_pLogOutput->textCursor();
        cursor.clearSelection();
        m_pLogOutput->setTextCursor(cursor);
        return;
    }

    QTextCursor startCursor = m_pLogOutput->textCursor();
    startCursor.movePosition(QTextCursor::Start);
    m_pLogOutput->setTextCursor(startCursor);
    findMatch(false);
    updateSearchStatus(text);
}

void LogWindow::findNext()
{
    findMatch(false);
    updateSearchStatus(m_pLineEditSearch->text());
}

void LogWindow::findPrevious()
{
    findMatch(true);
    updateSearchStatus(m_pLineEditSearch->text());
}

bool LogWindow::findMatch(bool backward)
{
    const QString query = m_pLineEditSearch->text();
    if (query.isEmpty()) {
        return false;
    }

    const QTextDocument::FindFlags flags =
        backward ? QTextDocument::FindBackward : QTextDocument::FindFlags();

    if (m_pLogOutput->find(query, flags)) {
        return true;
    }

    // Wrap around to the opposite end of the document
    QTextCursor cursor = m_pLogOutput->textCursor();
    cursor.movePosition(backward ? QTextCursor::End : QTextCursor::Start);
    m_pLogOutput->setTextCursor(cursor);
    return m_pLogOutput->find(query, flags);
}

void LogWindow::updateSearchStatus(const QString& query)
{
    if (query.isEmpty()) {
        m_pLabelSearchStatus->clear();
        return;
    }

    const QString content = m_pLogOutput->toPlainText();
    int count = 0;
    qsizetype pos = 0;
    while ((pos = content.indexOf(query, pos, Qt::CaseInsensitive)) != -1) {
        ++count;
        pos += query.size();
    }

    if (count == 0) {
        m_pLabelSearchStatus->setText(tr("No matches"));
    }
    else if (count == 1) {
        m_pLabelSearchStatus->setText(tr("1 match"));
    }
    else {
        m_pLabelSearchStatus->setText(tr("%1 matches").arg(count));
    }
}
