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

#include "SyncName.h"

#include <QRandomGenerator>
#include <QSysInfo>
#include <algorithm>
#include <iterator>

namespace
{
    constexpr const char* Moods[] = {
        "Brave",      "Bouncy", "Bright",  "Busy",     "Calm",    "Cheerful", "Clever", "Cosmic", "Cozy",   "Curious",
        "Daring",     "Dizzy",  "Fancy",   "Fearless", "Fluffy",  "Funky",    "Fuzzy",  "Gentle", "Giggly", "Golden",
        "Grumpy",     "Happy",  "Hungry",  "Jolly",    "Jumpy",   "Kind",     "Lazy",   "Lucky",  "Merry",  "Mighty",
        "Mysterious", "Noble",  "Patient", "Peppy",    "Polite",  "Proud",    "Quick",  "Quiet",  "Royal",  "Shiny",
        "Silly",      "Sleepy", "Sneaky",  "Snappy",   "Sparkly", "Speedy",   "Sunny",  "Tiny",   "Witty",  "Wobbly"};

    struct Thing
    {
        const char* icon;
        const char* name;
    };
    constexpr Thing Things[] = {{"cat", "Cat"},
                                {"dog", "Dog"},
                                {"bird", "Bird"},
                                {"fish", "Fish"},
                                {"rabbit", "Rabbit"},
                                {"turtle", "Turtle"},
                                {"squirrel", "Squirrel"},
                                {"snail", "Snail"},
                                {"rat", "Rat"},
                                {"bug", "Bug"},
                                {"panda", "Panda"},
                                {"worm", "Worm"},
                                {"apple", "Apple"},
                                {"banana", "Banana"},
                                {"cherry", "Cherry"},
                                {"grape", "Grape"},
                                {"citrus", "Lemon"},
                                {"carrot", "Carrot"},
                                {"nut", "Nut"},
                                {"croissant", "Croissant"},
                                {"donut", "Donut"},
                                {"pizza", "Pizza"},
                                {"cookie", "Cookie"},
                                {"ice-cream-cone", "Ice Cream"},
                                {"cake", "Cake"},
                                {"candy", "Candy"},
                                {"popcorn", "Popcorn"},
                                {"sandwich", "Sandwich"},
                                {"egg", "Egg"},
                                {"rocket", "Rocket"},
                                {"ghost", "Ghost"},
                                {"bot", "Robot"},
                                {"crown", "Crown"},
                                {"guitar", "Guitar"},
                                {"drum", "Drum"},
                                {"anchor", "Anchor"},
                                {"sailboat", "Sailboat"},
                                {"umbrella", "Umbrella"},
                                {"flame", "Flame"},
                                {"gem", "Diamond"},
                                {"feather", "Feather"},
                                {"shell", "Shell"},
                                {"sprout", "Sprout"},
                                {"clover", "Clover"},
                                {"snowflake", "Snowflake"},
                                {"sun", "Sun"},
                                {"moon", "Moon"}};
} // namespace

SyncName::Name SyncName::random(const QString& current)
{
    auto* random = QRandomGenerator::system();
    Name result;
    do {
        const auto& mood = Moods[random->bounded(static_cast<int>(std::size(Moods)))];
        const auto& thing = Things[random->bounded(static_cast<int>(std::size(Things)))];
        result = {QLatin1String(mood) + QLatin1Char(' ') + QLatin1String(thing.name), QLatin1String(thing.icon)};
    } while (result.name == current);
    return result;
}

QStringList SyncName::icons()
{
    QStringList result;
    for (const auto& thing : Things) {
        result.append(QLatin1String(thing.icon));
    }
    return result;
}

QString SyncName::picture(const QString& icon)
{
    const bool known = std::any_of(std::begin(Things), std::end(Things), [&icon](const Thing& thing) {
        return icon == QLatin1String(thing.icon);
    });
    return QStringLiteral("device-") + (known ? icon : QStringLiteral("unknown"));
}
