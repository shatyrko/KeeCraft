/*
 *  Copyright (C) 2026 Oleksiy Shatyrko
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 2 or (at your option)
 *  version 3 of the License.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef KEEWARDEN_ENTRYCONTROLS_H
#define KEEWARDEN_ENTRYCONTROLS_H

#include "core/VaultSession.h"

#include <QCalendarWidget>
#include <QMenu>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>

// To be called after something was shown or hidden. A form in a form takes several rounds to find its size, and
// each of them would be painted: things flash at the wrong place for a moment.
void settleLayouts();

// As wide as the longest of its texts, so that nothing beside it moves when the text changes
class SteadyButton final : public QPushButton
{
public:
    SteadyButton(const QStringList& texts, QWidget* parent);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

private:
    QStringList m_texts;
};

// A button that shows what is chosen and opens a menu with the other choices
class ChoiceButton final : public QPushButton
{
public:
    ChoiceButton(const QString& name, QMenu* menu, QWidget* parent);
    // Long texts are cut off and stay complete in the tooltip
    void showChoice(const QIcon& icon, const QString& text, const QString& tip);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    int edge() const;
};

// A number with a minus and a plus beside it, no higher than a button. The number can also be typed.
class NumberStepper final : public QPushButton
{
    Q_OBJECT

public:
    // "text" is what stands there, with %1 for the number. A click goes to the next multiple of "step".
    NumberStepper(const QString& name, const QString& text, const QString& tip, QWidget* parent);
    void setRange(int lowest, int highest, int step = 1);
    void setValue(int value);
    int value() const;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void valueChanged(int value);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    int sideAt(const QPoint& pos) const;
    void go(int direction);
    void finishTyping();

    QString m_text;
    QString m_tip;
    QString m_typed; // While somebody types, empty otherwise
    QTimer m_repeat;
    int m_lowest = 0;
    int m_highest = 99;
    int m_step = 1;
    int m_value = 0;
    int m_hover = 0; // -1 is the minus, 1 is the plus
    int m_pressed = 0;
};

// Stays open while lines are ticked, until something else is clicked
class TickMenu final : public QMenu
{
public:
    using QMenu::QMenu;

protected:
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
};

// Icons and names, of which one is chosen. A folder stands under the folder it is in, with its icon.
class ChoiceMenu final : public QMenu
{
public:
    using QMenu::QMenu;
    QAction* addChoice(const QIcon& icon, const QString& name, int depth, bool chosen);

protected:
    void paintEvent(QPaintEvent* event) override;
};

// A month to click a day in, for a menu
class DayPicker final : public QCalendarWidget
{
public:
    explicit DayPicker(QWidget* parent);

protected:
    void paintCell(QPainter* painter, const QRect& rect, QDate date) const override;
};

// How strong a password is: a thin line, in Glass a small tube of light
class StrengthBar final : public QProgressBar
{
public:
    explicit StrengthBar(QWidget* parent);
    void setStrength(const VaultSession::PasswordStrength& strength);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    VaultSession::PasswordStrength::Quality m_quality = VaultSession::PasswordStrength::Quality::Empty;
};

// The title of a part that is seldom needed. A click opens and closes it. At the right it says what is set there.
class FoldButton final : public QPushButton
{
public:
    FoldButton(const QString& title, QWidget* content, QWidget* parent);
    void setSummary(const QString& summary);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString m_summary;
};

#endif // KEEWARDEN_ENTRYCONTROLS_H
