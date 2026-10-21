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

#include <somi/tests/test.h>
#include <somi/dsi.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// тестирование класса somi::dsi::node
// DICOM Fast Indexed Tree

// DICOM-теги, используемые в тестах
static const unsigned int TAG_PATIENT_NAME = 0x00100010;    // PatientName
static const unsigned int TAG_PATIENT_ID = 0x00100020;      // PatientID
static const unsigned int TAG_STUDY_UID = 0x0020000D;       // StudyInstanceUID
static const unsigned int TAG_MODALITY = 0x00080060;        // Modality
static const unsigned int TAG_IMAGE_NUM = 0x00200013;       // ImageNumber (int)
static const unsigned int TAG_PIXEL_SPACING = 0x00280030;   // PixelSpacing (double)
static const unsigned int TAG_REFERENCED_SEQ = 0x00081115;  // ReferencedSeriesSequence
static const unsigned int TAG_BINARY = 0x7FE00010;          // PixelData (binary)

NSTEST(DsiCreateEmpty)
{
    // создание пустого узла и проверка базового состояния
    {
        somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
        NSCHECK(dsi.get_num_tags() == 0);
        NSCHECK(dsi.get_num_strs() == 0);
    }

    // явный вызов create()
    {
        somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
        NSCHECK(dsi.create());
        NSCHECK(dsi.get_num_tags() == 0);
        NSCHECK(dsi.get_num_strs() == 0);
    }

    // создание с нестандартными размерами буферов
    {
        somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
        NSCHECK(dsi.create(16, 16, 16));
        NSCHECK(dsi.get_num_tags() == 0);
        NSCHECK(dsi.get_num_strs() == 0);
    }

    return 0;
}

NSTEST(DsiStringTag)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());

    // add / find по числовому имени (DICOM-тег)
    NSCHECK(dsi.add(TAG_PATIENT_NAME, "Doe^John"));
    NSCHECK(dsi.get_num_tags() == 1);

    std::string value;
    NSCHECK(dsi.find(TAG_PATIENT_NAME, value));
    NSCHECK(value == "Doe^John");

    // findString
    NSCHECK(dsi.findString(TAG_PATIENT_NAME) == "Doe^John");
    // default, если тег отсутствует
    NSCHECK(dsi.findString(0x00080005, "default") == "default");

    // findTag + get_tag_string
    const somi::dsi::tag_item* item = dsi.findTag(TAG_PATIENT_NAME);
    NSCHECK(item != nullptr);
    NSCHECK(item->name == TAG_PATIENT_NAME);
    NSCHECK(dsi.get_string(item) == "Doe^John");

    // замена значения (replace=true)
    NSCHECK(dsi.add(TAG_PATIENT_NAME, "Smith^Jane"));
    NSCHECK(dsi.get_num_tags() == 1);
    NSCHECK(dsi.findString(TAG_PATIENT_NAME) == "Smith^Jane");

    return 0;
}

NSTEST(DsiStrTag)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());

    // add / find по строковому имени (aux поле)
    NSCHECK(dsi.add("patient_name", "Doe^John"));
    NSCHECK(dsi.get_num_strs() == 1);

    std::string value;
    NSCHECK(dsi.find("patient_name", value));
    NSCHECK(value == "Doe^John");

    NSCHECK(dsi.findString("patient_name") == "Doe^John");
    NSCHECK(dsi.findString("missing", "def") == "def");

    // findStr
    const somi::dsi::str_item* s = dsi.findStr("patient_name");
    NSCHECK(s != nullptr);
    NSCHECK(dsi.get_str_name(s) == "patient_name");
    NSCHECK(dsi.get_string(s) == "Doe^John");

    // matches
    NSCHECK(dsi.matches(true, "patient_name", "Doe^John"));
    NSCHECK(!dsi.matches(true, "patient_name", "doe^john"));
    NSCHECK(dsi.matches(false, "patient_name", "doe^john"));
    NSCHECK(!dsi.matches(true, "absent", "any"));

    // перечисление всех str-полей
    NSCHECK(dsi.get_str(0) == s);
    NSCHECK(dsi.get_str(1) == nullptr);  // за пределами

    return 0;
}

NSTEST(DsiNumericTags)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());

    // целочисленный тег
    NSCHECK(dsi.add(TAG_IMAGE_NUM, 42));
    NSCHECK(dsi.findi(TAG_IMAGE_NUM) == 42);
    NSCHECK(dsi.findi(TAG_IMAGE_NUM, 0) == 42);
    // default при отсутствии
    NSCHECK(dsi.findi(TAG_STUDY_UID, -1) == -1);

    const somi::dsi::tag_item* item = dsi.findTag(TAG_IMAGE_NUM);
    NSCHECK(item != nullptr);
    NSCHECK(dsi.get_value<int>(item) == 42);

    // вещественный тег
    NSCHECK(dsi.add(TAG_PIXEL_SPACING, 1.5));
    NSCHECK(dsi.findd(TAG_PIXEL_SPACING) == 1.5);
    NSCHECK(dsi.findd(TAG_PIXEL_SPACING, 0.0) == 1.5);
    NSCHECK(dsi.findd(TAG_STUDY_UID, 3.25) == 3.25);

    // int64 по строковому имени (str-поле)
    NSCHECK(dsi.add64("study_size", int64_t(1234567890123LL)));
    NSCHECK(dsi.findi64("study_size") == int64_t(1234567890123LL));
    NSCHECK(dsi.findi64("missing", int64_t(-7)) == -7);
    NSCHECK(dsi.findu64("study_size") == uint64_t(1234567890123LL));

    // int64 по числовому имени (тег)
    NSCHECK(dsi.add64(TAG_STUDY_UID, int64_t(9876543210LL)));
    NSCHECK(dsi.findi64(TAG_STUDY_UID) == int64_t(9876543210LL));

    return 0;
}

NSTEST(DsiMultiplicity)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());

    // массив целых значений с multiplicy
    const int ints[] = { 10, 20, 30 };
    NSCHECK(dsi.add(TAG_PIXEL_SPACING, ints, 3));

    const somi::dsi::tag_item* item = dsi.findTag(TAG_PIXEL_SPACING);
    NSCHECK(item != nullptr);
    NSCHECK(item->multiplicy == 3);
    NSCHECK(dsi.get_value<int>(item, 0) == 10);
    NSCHECK(dsi.get_value<int>(item, 1) == 20);
    NSCHECK(dsi.get_value<int>(item, 2) == 30);
    NSCHECK(dsi.get_value<int>(item, 5, -1) == -1);  // pos за пределами -> def

    // массив int64
    const int64_t i64s[] = { int64_t(1), int64_t(2), int64_t(3) };
    NSCHECK(dsi.add(TAG_STUDY_UID, i64s, 3));
    const somi::dsi::tag_item* item64 = dsi.findTag(TAG_STUDY_UID);
    NSCHECK(item64 != nullptr);
    NSCHECK(item64->multiplicy == 3);
    NSCHECK(dsi.get_value<int64_t>(item64, 2) == int64_t(3));

    return 0;
}

NSTEST(DsiSubItems)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());

    // subitem по строковому имени
    somi::dsi::node* objects = dsi.setMap("objects");
    NSCHECK(objects != nullptr);
    NSCHECK(dsi.get_num_strs() == 1);

    somi::dsi::node* o1 = objects->setMap("object1");
    NSCHECK(o1 != nullptr);
    NSCHECK(o1->add("uid", "1.2.3.4"));
    NSCHECK(o1->add("size", 100));

    // поиск вложенных узлов
    const somi::dsi::node* found = dsi.findSubStr("objects");
    NSCHECK(found != nullptr);
    NSCHECK(found->findSubStr("object1") != nullptr);
    NSCHECK(found->findSubStr("object1")->findString("uid") == "1.2.3.4");
    NSCHECK(found->findSubStr("object1")->findi("size") == 100);

    // отсутствующий subitem
    NSCHECK(dsi.findSubStr("absent") == nullptr);
    NSCHECK(found->findSubStr("absent") == nullptr);

    // subitem по числовому имени (DICOM sequence)
    somi::dsi::node* seq = dsi.setMap(TAG_REFERENCED_SEQ);
    NSCHECK(seq != nullptr);
    NSCHECK(dsi.get_num_tags() == 1);
    NSCHECK(dsi.findSubTag(TAG_REFERENCED_SEQ) == seq);

    // вложенный тег в sequence
    NSCHECK(seq->add(TAG_STUDY_UID, "9.9.9"));
    const somi::dsi::node* seqFound = dsi.findSubTag(TAG_REFERENCED_SEQ);
    NSCHECK(seqFound != nullptr);
    NSCHECK(seqFound->findString(TAG_STUDY_UID) == "9.9.9");

    return 0;
}

NSTEST(DsiRemoveMove)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());

    NSCHECK(dsi.add("key1", "value1"));
    NSCHECK(dsi.add("key2", "value2"));
    NSCHECK(dsi.get_num_strs() == 2);

    // remove
    NSCHECK(dsi.remove("key1"));
    NSCHECK(dsi.get_num_strs() == 1);
    NSCHECK(dsi.findStr("key1") == nullptr);
    NSCHECK(dsi.findString("key1", "gone") == "gone");

    // remove несуществующего
    NSCHECK(!dsi.remove("absent"));

    // move: переименование str-поля
    NSCHECK(dsi.move("key2", "key3"));
    NSCHECK(dsi.findStr("key2") == nullptr);
    NSCHECK(dsi.findStr("key3") != nullptr);
    NSCHECK(dsi.findString("key3") == "value2");

    // move несуществующего
    NSCHECK(!dsi.move("absent", "key4"));

    // теги (числовые имена)
    NSCHECK(dsi.add(TAG_PATIENT_ID, "P001"));
    NSCHECK(dsi.findTag(TAG_PATIENT_ID) != nullptr);
    NSCHECK(dsi.remove(TAG_PATIENT_ID));
    NSCHECK(dsi.findTag(TAG_PATIENT_ID) == nullptr);
    NSCHECK(!dsi.remove(TAG_PATIENT_ID));

    NSCHECK(dsi.add(TAG_MODALITY, "CT"));
    NSCHECK(dsi.move(TAG_MODALITY, TAG_PATIENT_ID));
    NSCHECK(dsi.findTag(TAG_MODALITY) == nullptr);
    NSCHECK(dsi.findTag(TAG_PATIENT_ID) != nullptr);
    NSCHECK(dsi.findString(TAG_PATIENT_ID) == "CT");

    return 0;
}

NSTEST(DsiSerialization)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());

    NSCHECK(dsi.add(TAG_PATIENT_NAME, "Doe^John"));
    NSCHECK(dsi.add("study_uid", "1.2.3.4.5"));
    NSCHECK(dsi.add(TAG_IMAGE_NUM, 7));
    somi::dsi::node* objects = dsi.setMap("objects");
    NSCHECK(objects != nullptr);
    somi::dsi::node* o1 = objects->setMap("o1");
    NSCHECK(o1 != nullptr);
    NSCHECK(o1->add("uid", "9.9.9.9"));

    // массивы/имитация SQ
    somi::dsi::node* a1 = objects->setArray(TAG_REFERENCED_SEQ);
    NSCHECK(a1 != nullptr);
    somi::dsi::node* i1 = a1->insertMap(0);
    NSCHECK(i1 != nullptr);
    NSCHECK(i1->add(TAG_PATIENT_NAME, "Doe^John^i1"));
    somi::dsi::node* i2 = a1->insertMap(1);
    NSCHECK(i2 != nullptr);
    NSCHECK(i2->add(TAG_PATIENT_NAME, "Doe^John^i2"));
    somi::dsi::node* i3 = a1->insertMap(1);
    NSCHECK(i3 != nullptr);
    NSCHECK(i3->add(TAG_PATIENT_NAME, "Doe^John^i3"));

    const std::string fileName = "dsi_serialization_test.dsi";
    std::remove(fileName.c_str());

    // запись на диск
    NSCHECK(dsi.write(fileName, true, false).good());

    // чтение обратно
    somi::dsi::node restored(somi::dsi::item_type_t::MAP);
    NSCHECK(restored.read(fileName, false).good());

    // проверка типа
    NSCHECK(restored.isMap());

    // проверка содержимого
    NSCHECK(restored.findString(TAG_PATIENT_NAME) == "Doe^John");
    NSCHECK(restored.findString("study_uid") == "1.2.3.4.5");
    NSCHECK(restored.findi(TAG_IMAGE_NUM) == 7);

    const somi::dsi::node* rObjects = restored.findSubStr("objects");
    NSCHECK(rObjects != nullptr);
    const somi::dsi::node* rO1 = rObjects->findSubStr("o1");
    NSCHECK(rO1 != nullptr);
    NSCHECK(rO1->findString("uid") == "9.9.9.9");
    const somi::dsi::node* rA1 = rObjects->findSubTag(TAG_REFERENCED_SEQ);
    NSCHECK(rA1 != nullptr);
    NSCHECK(rA1->isArray());
    const somi::dsi::node* rI1 = rA1->findSubTag(0);
    NSCHECK(rI1 != nullptr);
    NSCHECK(rI1->isMap());
    NSCHECK(rI1->findString(TAG_PATIENT_NAME) == "Doe^John^i1");
    const somi::dsi::node* rI2 = rA1->findSubTag(2);
    NSCHECK(rI2 != nullptr);
    NSCHECK(rI2->isMap());
    NSCHECK(rI2->findString(TAG_PATIENT_NAME) == "Doe^John^i2");
    const somi::dsi::node* rI3 = rA1->findSubTag(1);
    NSCHECK(rI3 != nullptr);
    NSCHECK(rI3->isMap());
    NSCHECK(rI3->findString(TAG_PATIENT_NAME) == "Doe^John^i3");

    std::remove(fileName.c_str());

    return 0;
}

NSTEST(DsiCopy)
{
    somi::dsi::node src(somi::dsi::item_type_t::MAP);
    NSCHECK(src.create());
    NSCHECK(src.add(TAG_PATIENT_NAME, "Doe^John"));
    NSCHECK(src.add("note", "hello"));
    somi::dsi::node* objects = src.setMap("objects");
    NSCHECK(objects != nullptr);
    NSCHECK(objects->add("count", 5));

    // конструктор копирования
    somi::dsi::node copy(src);
    NSCHECK(copy.get_num_tags() == src.get_num_tags());
    NSCHECK(copy.get_num_strs() == src.get_num_strs());
    NSCHECK(copy.findString(TAG_PATIENT_NAME) == "Doe^John");
    NSCHECK(copy.findString("note") == "hello");
    const somi::dsi::node* cObjects = copy.findSubStr("objects");
    NSCHECK(cObjects != nullptr);
    NSCHECK(cObjects->findi("count") == 5);

    // оператор присваивания
    somi::dsi::node assigned(somi::dsi::item_type_t::MAP);
    assigned = src;
    NSCHECK(assigned.findString(TAG_PATIENT_NAME) == "Doe^John");
    NSCHECK(assigned.findString("note") == "hello");
    const somi::dsi::node* aObjects = assigned.findSubStr("objects");
    NSCHECK(aObjects != nullptr);
    NSCHECK(aObjects->findi("count") == 5);

    // копии независимы от исходника
    NSCHECK(copy.add(TAG_PATIENT_ID, "P999"));
    NSCHECK(copy.get_num_tags() == src.get_num_tags() + 1);
    NSCHECK(src.findTag(TAG_PATIENT_ID) == nullptr);

    return 0;
}

NSTEST(DsiToString)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());

    NSCHECK(dsi.add(TAG_PATIENT_NAME, "Doe"));
    NSCHECK(dsi.add("aux_field", "value"));

    std::string text = dsi.toString();
    NSCHECK(!text.empty());
    // строковые теги выводятся как TAG [....], STR
    NSCHECK(text.find("Doe") != std::string::npos);
    NSCHECK(text.find("value") != std::string::npos);

    // dump в буфер
    std::string buffer;
    dsi.dump(buffer, [](std::string_view) {});
    NSCHECK(!buffer.empty());

    return 0;
}

NSTEST(DsiGetString)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());

    // значение с разделителем компонентов value multiplicity ('\')
    NSCHECK(dsi.add(TAG_MODALITY, "CT\\MR\\US", 1));
    const somi::dsi::tag_item* item = dsi.findTag(TAG_MODALITY);
    NSCHECK(item != nullptr);

    std::string value;
    // весь массив
    NSCHECK(dsi.getString(item, value));
    NSCHECK(value == "CT\\MR\\US");

    // отдельные компоненты по позиции
    NSCHECK(dsi.getString(item, value, 0));
    NSCHECK(value == "CT");
    NSCHECK(dsi.getString(item, value, 1));
    NSCHECK(value == "MR");
    NSCHECK(dsi.getString(item, value, 2));
    NSCHECK(value == "US");

    // getStrings возвращает вектор компонентов
    std::vector<std::string> parts;
    NSCHECK(dsi.getStrings(item, parts));
    NSCHECK(parts.size() == 3);
    NSCHECK(parts[0] == "CT");
    NSCHECK(parts[1] == "MR");
    NSCHECK(parts[2] == "US");

    // getString для str_item
    NSCHECK(dsi.add("full_name", "Doe\\Jane"));
    const somi::dsi::str_item* s = dsi.findStr("full_name");
    NSCHECK(s != nullptr);
    NSCHECK(dsi.getString(s, value, 0));
    NSCHECK(value == "Doe");
    NSCHECK(dsi.getString(s, value, 1));
    NSCHECK(value == "Jane");

    return 0;
}

NSTEST(DsiBinary)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());

    const char data[] = { 0x00, 0x01, 0x02, 0x03, static_cast<char>(0xFF) };
    NSCHECK(dsi.addb(TAG_BINARY, data, sizeof(data)));

    const somi::dsi::tag_item* item = dsi.findTag(TAG_BINARY);
    NSCHECK(item != nullptr);
    auto bin = dsi.get_binary(item);
    NSCHECK(!bin.empty());
    NSCHECK(bin.size() == sizeof(data));
    NSCHECK(std::memcmp(bin.data(), data, sizeof(data)) == 0);

    // бинарные данные сохраняются при round-trip
    const std::string fileName = "dsi_binary_test.dsi";
    std::remove(fileName.c_str());
    NSCHECK(dsi.write(fileName, true, false).good());

    somi::dsi::node restored(somi::dsi::item_type_t::MAP);
    NSCHECK(restored.read(fileName, false).good());
    const somi::dsi::tag_item* rItem = restored.findTag(TAG_BINARY);
    NSCHECK(rItem != nullptr);
    NSCHECK(rItem->len == sizeof(data));
    NSCHECK(std::memcmp(restored.get_binary(rItem).data(), data, sizeof(data)) == 0);

    std::remove(fileName.c_str());

    return 0;
}

NSTEST(DsiAttach)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());
    NSCHECK(dsi.add("key", "value"));

    // attach захватывает данные из другого узла без копирования
    somi::dsi::node other(somi::dsi::item_type_t::MAP);
    NSCHECK(other.get_num_strs() == 0);
    other.attach(dsi);
    NSCHECK(other.findString("key") == "value");

    // оператор += объединяет узлы
    somi::dsi::node base(somi::dsi::item_type_t::MAP);
    base.create();
    NSCHECK(base.add("a", "1"));

    somi::dsi::node extra(somi::dsi::item_type_t::MAP);
    extra.create();
    NSCHECK(extra.add("b", "2"));

    base += extra;
    NSCHECK(base.findString("a") == "1");
    NSCHECK(base.findString("b") == "2");

    return 0;
}