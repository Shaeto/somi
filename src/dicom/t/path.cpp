/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program.  If not, see <https://gnu.org>.
 */

/** Тест классов somi::dicom::Path и somi::dicom::PathNode.
 *
 *  Покрываются:
 *  - конструкторы PathNode от числовых параметров и их геттеры
 *  - разбор строкового представления узла: NAME, (gggg,eeee), ggggeeee,
 *    индексы [i], диапазоны групп/элементов, в т.ч. -o-/-e-
 *  - ошибочные строковые представления (должны бросать std::invalid_argument)
 *  - метод PathNode::matches()
 *  - Path::separatePathNodes(): простые и составные пути, разрешенные и
 *    запрещенные диапазоны, некорректные пути
 */

#include <somi/tests/test.h>
#include <somi/dicom/path.h>
#include <somi/dicom/error.h>
#include <dcmtk/dcmdata/dcvr.h>
#include <dcmtk/ofstd/ofcond.h>
#include <list>

class OFLogger;

extern OFLogger testLogger;

using namespace std::string_literals;

NSTEST(PathNodeSimpleConstructors)
{
    // (g, e)
    {
        somi::dicom::PathNode n(0x0010, 0x0010);
        NSCHECK(n.getGroup() == 0x0010);
        NSCHECK(n.getElement() == 0x0010);
        NSCHECK(n.getItemNo() == -1);
        NSCHECK(n.getEVR() == EVR_UNKNOWN);
        NSCHECK(n.isSingleTag());
        NSCHECK(n.isSingleGroup());
        NSCHECK(n.isSingleElement());
    }

    // (g, e, evr)
    {
        somi::dicom::PathNode n(0x0010, 0x0010, EVR_PN);
        NSCHECK(n.getGroup() == 0x0010);
        NSCHECK(n.getElement() == 0x0010);
        NSCHECK(n.getItemNo() == -1);
        NSCHECK(n.getEVR() == EVR_PN);
    }

    // (g, e, itemNo)
    {
        somi::dicom::PathNode n(0x0010, 0x0010, 3);
        NSCHECK(n.getItemNo() == 3);
        NSCHECK(n.getEVR() == EVR_UNKNOWN);
    }

    // (g, e, evr, itemNo)
    {
        somi::dicom::PathNode n(0x0010, 0x0010, EVR_PN, 5);
        NSCHECK(n.getItemNo() == 5);
        NSCHECK(n.getEVR() == EVR_PN);
    }

    // matches() для одиночного тега
    {
        somi::dicom::PathNode n(0x0010, 0x0010);
        NSCHECK(n.matches(0x0010, 0x0010));
        NSCHECK(!n.matches(0x0010, 0x0020));
        NSCHECK(!n.matches(0x0008, 0x0010));
        NSCHECK(!n.matches(0x0000, 0x0000));
    }

    return 0;
}

NSTEST(PathNodeStringParse)
{
    // имя тега из словаря
    {
        somi::dicom::PathNode n("PatientName", false);
        NSCHECK(n.getGroup() == 0x0010);
        NSCHECK(n.getElement() == 0x0010);
        NSCHECK(n.getEVR() == EVR_PN);
        NSCHECK(n.getItemNo() == -1);
        NSCHECK(n.isSingleTag());
    }

    // формат (gggg,eeee)
    {
        somi::dicom::PathNode n("(0010,0010)", false);
        NSCHECK(n.getGroup() == 0x0010);
        NSCHECK(n.getElement() == 0x0010);
        NSCHECK(n.getEVR() == EVR_PN);
        NSCHECK(n.getItemNo() == -1);
    }

    // формат ggggeeee (8 hex цифр)
    {
        somi::dicom::PathNode n("00100010", false);
        NSCHECK(n.getGroup() == 0x0010);
        NSCHECK(n.getElement() == 0x0010);
        NSCHECK(n.getEVR() == EVR_PN);
    }

    // имя в скобках
    {
        somi::dicom::PathNode n("(PatientName)", false);
        NSCHECK(n.getGroup() == 0x0010);
        NSCHECK(n.getElement() == 0x0010);
    }

    // индекс элемента [i]
    {
        somi::dicom::PathNode n("PatientName[0]", false);
        NSCHECK(n.getGroup() == 0x0010);
        NSCHECK(n.getElement() == 0x0010);
        NSCHECK(n.getItemNo() == 0);
    }

    {
        somi::dicom::PathNode n("PatientName[7]", false);
        NSCHECK(n.getItemNo() == 7);
    }

    // -1 означает "без индекса" и разрешен
    {
        somi::dicom::PathNode n("PatientName[-1]", false);
        NSCHECK(n.getItemNo() == -1);
    }

    // индекс в числовом формате
    {
        somi::dicom::PathNode n("(0040,0100)[0]", false);
        NSCHECK(n.getGroup() == 0x0040);
        NSCHECK(n.getElement() == 0x0100);
        NSCHECK(n.getItemNo() == 0);
    }

    {
        somi::dicom::PathNode n("00100010[2]", false);
        NSCHECK(n.getGroup() == 0x0010);
        NSCHECK(n.getElement() == 0x0010);
        NSCHECK(n.getItemNo() == 2);
    }

    // элемент и группу можно задавать в разных нотациях
    {
        somi::dicom::PathNode n("(0008,0018)", false);
        NSCHECK(n.getGroup() == 0x0008);
        NSCHECK(n.getElement() == 0x0018);
    }

    return 0;
}

NSTEST(PathNodeStringInvalid)
{
    // пустой узел
    CHECK_THROW(somi::dicom::PathNode("", false));

    // нет закрывающей скобки
    CHECK_THROW(somi::dicom::PathNode("(0010,0010", false));

    // мусор после скобки
    CHECK_THROW(somi::dicom::PathNode("(0010,0010)xyz", false));

    // некорректный числовой тег
    CHECK_THROW(somi::dicom::PathNode("(zzzz,zzzz)", false));

    // несуществующее имя тега
    CHECK_THROW(somi::dicom::PathNode("NoSuchTagName", false));

    // нет имени/числа до индекса
    CHECK_THROW(somi::dicom::PathNode("[0]", false));

    // индекс меньше -1
    CHECK_THROW(somi::dicom::PathNode("PatientName[-2]", false));

    // нечисловой индекс
    CHECK_THROW(somi::dicom::PathNode("PatientName[abc]", false));

    // пустой индекс
    CHECK_THROW(somi::dicom::PathNode("PatientName[]", false));

    // нет закрывающей ]
    CHECK_THROW(somi::dicom::PathNode("PatientName[0", false));

    return 0;
}

NSTEST(PathNodeRanges)
{
    // диапазон групп и элементов (gggg-gggg,eeee-eeee)
    {
        somi::dicom::PathNode n("(0010-007f,0000-ffff)", true);
        NSCHECK(!n.isSingleGroup());
        NSCHECK(!n.isSingleElement());
        NSCHECK(!n.isSingleTag());
        NSCHECK(n.getGroup() == 0x0010);
        NSCHECK(n.getElement() == 0x0000);

        NSCHECK(n.matches(0x0010, 0x0000));
        NSCHECK(n.matches(0x007f, 0xffff));
        NSCHECK(!n.matches(0x000f, 0x0000)); // группа ниже диапазона
        NSCHECK(!n.matches(0x0080, 0x0000)); // группа выше диапазона
        // элемент: диапазон 0000-ffff покрывает все значения Uint16,
        // поэтому любой элемент подходит, если группа в диапазоне
        NSCHECK(n.matches(0x0030, 0x1234));
    }

    // нечетные группы (gggg-o-gggg,...)
    {
        somi::dicom::PathNode n("(0010-o-7fff,0010-0010)", true);
        NSCHECK(n.matches(0x0011, 0x0010));
        NSCHECK(n.matches(0x7fff, 0x0010));
        NSCHECK(!n.matches(0x0010, 0x0010)); // четная группа не входит
        NSCHECK(!n.matches(0x0012, 0x0010));
        NSCHECK(!n.matches(0x8000, 0x0010)); // выше диапазона
    }

    // четные группы (gggg-e-gggg,...)
    {
        somi::dicom::PathNode n("(0010-e-7fff,0000-ffff)", true);
        NSCHECK(n.matches(0x0010, 0xffff));
        NSCHECK(n.matches(0x7ffe, 0x0000));
        NSCHECK(!n.matches(0x0011, 0x0000)); // нечетная группа не входит
        NSCHECK(!n.matches(0x0000, 0x0000)); // ниже диапазона
    }

    // только диапазон элементов
    {
        somi::dicom::PathNode n("(0010,0000-00ff)", true);
        NSCHECK(n.isSingleGroup());
        NSCHECK(!n.isSingleElement());
        NSCHECK(!n.isSingleTag());
        NSCHECK(n.matches(0x0010, 0x0000));
        NSCHECK(n.matches(0x0010, 0x00ff));
        NSCHECK(!n.matches(0x0010, 0x0100));
        NSCHECK(!n.matches(0x0011, 0x0000)); // группа одиночная
    }

    // только диапазон групп
    {
        somi::dicom::PathNode n("(0010-007f,0010)", true);
        NSCHECK(!n.isSingleGroup());
        NSCHECK(n.isSingleElement());
        NSCHECK(!n.isSingleTag());
        NSCHECK(n.matches(0x0030, 0x0010));
        NSCHECK(!n.matches(0x0009, 0x0010)); // ниже диапазона
        NSCHECK(!n.matches(0x0010, 0x0020)); // элемент одиночный
    }

    // диапазоны запрещены при allow_ranges = false
    CHECK_THROW(somi::dicom::PathNode("(0010-007f,0010)", false));
    CHECK_THROW(somi::dicom::PathNode("(0010-o-7fff,0010)", false));
    CHECK_THROW(somi::dicom::PathNode("(0010-e-7fff,0010)", false));

    // некорректный синтаксис диапазона
    CHECK_THROW(somi::dicom::PathNode("(0010-o-,0010)", true));
    CHECK_THROW(somi::dicom::PathNode("(0010-7fff)", true)); // нет запятой
    CHECK_THROW(somi::dicom::PathNode("(0010-7fff,)", true)); // пустой элемент

    return 0;
}

NSTEST(PathSeparatePathNodes)
{
    // один узел без точки
    {
        somi::dicom::PathNodes nodes;
        OFCondition cond = somi::dicom::Path::separatePathNodes("PatientName", false, nodes);
        NSCHECK(cond.good());
        NSCHECK(nodes.size() == 1);
        NSCHECK(nodes.front().getGroup() == 0x0010);
        NSCHECK(nodes.front().getElement() == 0x0010);
        NSCHECK(nodes.front().getItemNo() == -1);
    }

    // один узел с индексом
    {
        somi::dicom::PathNodes nodes;
        OFCondition cond = somi::dicom::Path::separatePathNodes("(0040,0100)[0]", false, nodes);
        NSCHECK(cond.good());
        NSCHECK(nodes.size() == 1);
        NSCHECK(nodes.front().getGroup() == 0x0040);
        NSCHECK(nodes.front().getElement() == 0x0100);
        NSCHECK(nodes.front().getItemNo() == 0);
    }

    // составной путь
    {
        somi::dicom::PathNodes nodes;
        OFCondition cond = somi::dicom::Path::separatePathNodes("(0040,0100)[0].(0040,0001)", false, nodes);
        NSCHECK(cond.good());
        NSCHECK(nodes.size() == 2);
        auto it = nodes.begin();
        NSCHECK(it->getGroup() == 0x0040);
        NSCHECK(it->getElement() == 0x0100);
        NSCHECK(it->getItemNo() == 0);
        ++it;
        NSCHECK(it->getGroup() == 0x0040);
        NSCHECK(it->getElement() == 0x0001);
        NSCHECK(it->getItemNo() == -1);
    }

    // составной путь из имен
    {
        somi::dicom::PathNodes nodes;
        OFCondition cond = somi::dicom::Path::separatePathNodes("PatientName.StudyDate", false, nodes);
        NSCHECK(cond.good());
        NSCHECK(nodes.size() == 2);
        auto it = nodes.begin();
        NSCHECK(it->getGroup() == 0x0010);
        NSCHECK(it->getElement() == 0x0010);
        ++it;
        NSCHECK(it->getGroup() == 0x0008);
        NSCHECK(it->getElement() == 0x0020);
    }

    // диапазоны разрешены
    {
        somi::dicom::PathNodes nodes;
        OFCondition cond = somi::dicom::Path::separatePathNodes("(0010-o-7fff,0000-ffff).(0020,000d)", true, nodes);
        NSCHECK(cond.good());
        NSCHECK(nodes.size() == 2);
        auto it = nodes.begin();
        NSCHECK(!it->isSingleTag());
        NSCHECK(it->matches(0x0011, 0x0000));
        ++it;
        NSCHECK(it->isSingleTag());
        NSCHECK(it->getGroup() == 0x0020);
        NSCHECK(it->getElement() == 0x000d);
    }

    // диапазон запрещен -> ошибка с кодом ESomiDicomCond_PathNodeParseError
    {
        somi::dicom::PathNodes nodes;
        OFCondition cond = somi::dicom::Path::separatePathNodes("(0010-o-7fff,0000-ffff)", false, nodes);
        NSCHECK(cond.bad());
        NSCHECK(cond.code() == ESomiDicomCond_PathNodeParseError);
    }

    // некорректные пути
    {
        somi::dicom::PathNodes nodes;
        OFCondition cond = somi::dicom::Path::separatePathNodes("", false, nodes);
        NSCHECK(cond.bad());
        NSCHECK(cond.code() == ESomiDicomCond_PathNodeParseError);
    }

    {
        somi::dicom::PathNodes nodes;
        NSCHECK(somi::dicom::Path::separatePathNodes(".PatientName", false, nodes).bad());
    }

    {
        somi::dicom::PathNodes nodes;
        NSCHECK(somi::dicom::Path::separatePathNodes("PatientName.", false, nodes).bad());
    }

    {
        somi::dicom::PathNodes nodes;
        NSCHECK(somi::dicom::Path::separatePathNodes(".", false, nodes).bad());
    }

    {
        somi::dicom::PathNodes nodes;
        NSCHECK(somi::dicom::Path::separatePathNodes("PatientName[-2]", false, nodes).bad());
    }

    {
        somi::dicom::PathNodes nodes;
        NSCHECK(somi::dicom::Path::separatePathNodes("(0010,0010", false, nodes).bad());
    }

    return 0;
}