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
#include <somi/dataobj.h>
#include <somi/dsi.h>
#include <somi/dicom/path.h>

#include <dcmtk/dcmdata/dcdeftag.h>
#include <dcmtk/dcmdata/dcdatset.h>
#include <dcmtk/dcmdata/dcfilefo.h>
#include <dcmtk/dcmdata/dcitem.h>
#include <dcmtk/dcmdata/dcmetinf.h>
#include <dcmtk/dcmdata/dcobject.h>
#include <dcmtk/dcmdata/dctag.h>
#include <dcmtk/dcmdata/dcxfer.h>
#include <dcmtk/ofstd/ofcond.h>

#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

// тестирование класса somi::data::object

namespace
{

// разбор строкового DICOM-пути в объект Path
somi::dicom::Path makePath(const std::string& s)
{
    somi::dicom::Path p;
    p.parse(s, false);
    return p;
}

}  // namespace

NSTEST(ObjectCreate)
{
    // пустой объект
    {
        somi::data::object obj;
        NSCHECK(obj.getDset() == nullptr);
        NSCHECK(obj.getDff() == nullptr);
        NSCHECK(obj.getMeta() == nullptr);
        NSCHECK(obj.getStorageName().empty());
        NSCHECK(obj.getFreeAtExit());
        NSCHECK(obj.rejected() == 0);
    }

    // создание по DcmDataset с именем хранилища
    {
        somi::data::object obj(new DcmDataset(), nullptr, "storage1", true);
        NSCHECK(obj.getDset() != nullptr);
        NSCHECK(obj.getDff() == nullptr);
        NSCHECK(obj.getStorageName() == "storage1");
    }

    // создание по DcmFileFormat
    {
        somi::data::object obj(new DcmFileFormat(), nullptr, true);
        NSCHECK(obj.getDff() != nullptr);
        NSCHECK(obj.getDset() != nullptr);
        NSCHECK(obj.getMeta() != nullptr);
    }

    // создание по DcmDataset + DcmMetaInfo
    {
        DcmDataset* dset = new DcmDataset();
        DcmMetaInfo* meta = new DcmMetaInfo();
        somi::data::object obj(dset, meta, nullptr, true);
        NSCHECK(obj.getDset() == dset);
        NSCHECK(obj.getMeta() == meta);
    }

    // создание по const-ссылке на DcmDataset (глубокое копирование)
    {
        somi::data::object src(new DcmDataset(), nullptr, nullptr, true);
        src.setElement(DCM_PatientName, "Bender^Bending^Rodriguez");
        somi::data::object obj(*src.getDset());
        NSCHECK(obj.getDset() != nullptr);
        NSCHECK(obj.getDset() != src.getDset());
        NSCHECK(obj.getFreeAtExit());
        NSCHECK(obj.getElementAsString(DCM_PatientName, 0) == "Bender^Bending^Rodriguez");
    }

    // флаги
    {
        somi::data::object obj;
        obj.reject(7);
        NSCHECK(obj.rejected() == 7);
        obj.setCheckPrivateReservations(true);
        obj.setFreeAtExit(false);
        NSCHECK(!obj.getFreeAtExit());
    }

    return 0;
}

NSTEST(ObjectItem)
{
    // создание объекта поверх DcmItem с владением
    {
        somi::data::object obj(new DcmItem(), true);
        NSCHECK(obj.getDset() == nullptr);
        NSCHECK(obj.getDff() == nullptr);
        NSCHECK(obj.getMeta() == nullptr);

        NSCHECK(obj.setElement(DCM_PatientName, "Bender^Bending^Rodriguez").good());
        NSCHECK(obj.checkExists(DcmTag(0x0010, 0x0010)));
        NSCHECK(obj.getElementAsString(DCM_PatientName) == "Bender^Bending^Rodriguez");
        std::string s;
        NSCHECK(obj.getElementAsString(s, DCM_PatientName).good());
        NSCHECK(s == "Bender^Bending^Rodriguez");
        NSCHECK(obj.getNumElements(somi::dicom::Path()) == 1);

        // чтение по строковому пути
        NSCHECK(obj.setElement("(0010,0020)", "ID12345").good());
        std::string id;
        NSCHECK(obj.getElementAsString(id, makePath("(0010,0020)")).good());
        NSCHECK(id == "ID12345");
    }

    // без владения (free_at_exit = false) - элемент жив после уничтожения объекта
    {
        DcmItem* item = new DcmItem();
        {
            somi::data::object obj(item, false);
            obj.setElement(DCM_PatientID, "ID1");
            NSCHECK(obj.getElementAsString(DCM_PatientID) == "ID1");
        }
        NSCHECK(item->tagExists(DcmTag(0x0010, 0x0020)));
        delete item;
    }

    return 0;
}

NSTEST(ObjectSetGetElement)
{
    somi::data::object obj(new DcmDataset(), nullptr, nullptr, true);

    // установка по DcmTag и чтение по DcmTag (позиция по умолчанию -1 = всё значение)
    NSCHECK(obj.setElement(DCM_PatientName, "Bender^Bending^Rodriguez").good());
    NSCHECK(obj.getElementAsString(DCM_PatientName) == "Bender^Bending^Rodriguez");
    {
        std::string s;
        NSCHECK(obj.getElementAsString(s, DCM_PatientName).good());
        NSCHECK(s == "Bender^Bending^Rodriguez");
    }

    // установка и чтение по строковому пути (ключевое слово тега)
    NSCHECK(obj.setElement("PatientName", "Doe^John").good());
    NSCHECK(obj.getElementAsString(DCM_PatientName) == "Doe^John");

    // установка и чтение по строковому пути (формат (gggg,eeee))
    NSCHECK(obj.setElement("(0010,0020)", "ID12345").good());
    NSCHECK(obj.getElementAsString(DCM_PatientID, 0) == "ID12345");

    // установка и чтение через Path
    NSCHECK(obj.setElement(makePath("(0010,0030)"), "19800101").good());
    std::string date;
    NSCHECK(obj.getElementAsString(date, makePath("(0010,0030)")).good());
    NSCHECK(date == "19800101");

    // перезапись существующего элемента
    NSCHECK(obj.setElement(DCM_PatientName, "Smith^Jane").good());
    NSCHECK(obj.getElementAsString(DCM_PatientName) == "Smith^Jane");

    // отсутствующий тег -> ошибка
    {
        std::string missing;
        NSCHECK(obj.getElementAsString(missing, DCM_AccessionNumber, 0).bad());
        NSCHECK(missing.empty());
    }

    // чтение конкретной позиции многозначного элемента
    NSCHECK(obj.setElement(DCM_ImageType, "ORIGINAL\\SECONDARY").good());
    std::string one;
    NSCHECK(obj.getElementAsString(one, DCM_ImageType, 0).good());
    NSCHECK(one == "ORIGINAL");
    NSCHECK(obj.getElementAsString(one, DCM_ImageType, 1).good());
    NSCHECK(one == "SECONDARY");
    // позиция за пределами VM -> ошибка
    {
        std::string outOfRange;
        NSCHECK(obj.getElementAsString(outOfRange, DCM_ImageType, 2).bad());
    }

    return 0;
}

NSTEST(ObjectMatchResult)
{
    somi::data::object obj(new DcmDataset(), nullptr, nullptr, true);

    obj.setElement(DCM_PatientName, "Bender^Bending^Rodriguez");
    obj.setElement(DCM_Rows, "512");               // US - целочисленный
    obj.setElement("(5555,0011)", "1.5", EVR_FD);  // вещественный
    obj.setElement("(5555,0012)", "42", EVR_UL);   // целочисленный
    obj.setElement(DCM_PatientName, "Bender^Bending^Rodriguez");

    somi::data::object::get_result_type res;

    // строка
    res = std::monostate{};
    NSCHECK(obj.getElement(DCM_PatientName, res) == somi::data::object::morFound);
    NSCHECK(std::holds_alternative<std::string>(res) && std::get<std::string>(res) == "Bender^Bending^Rodriguez");

    // целочисленный US-тег
    res = std::monostate{};
    NSCHECK(obj.getElement(DCM_Rows, res) == somi::data::object::morFound);
    NSCHECK(std::holds_alternative<uint64_t>(res) && std::get<uint64_t>(res) == 512);

    // целочисленный UL-тег через строковый путь
    res = std::monostate{};
    NSCHECK(obj.getElement("(5555,0012)", res) == somi::data::object::morFound);
    NSCHECK(std::holds_alternative<uint64_t>(res) && std::get<uint64_t>(res) == 42);

    // вещественный FD-тег через Path
    res = std::monostate{};
    NSCHECK(obj.getElement(makePath("(5555,0011)"), res) == somi::data::object::morFound);
    NSCHECK(std::holds_alternative<double>(res) && std::get<double>(res) == 1.5);

    // asString = true - числовой тег читается как строка
    res = std::monostate{};
    NSCHECK(obj.getElement(makePath("(0028,0010)"), res, true) == somi::data::object::morFound);
    NSCHECK(std::holds_alternative<std::string>(res) && std::get<std::string>(res) == "512");

    // evr возвращает VR найденного тега
    DcmEVR evr = EVR_UNKNOWN;
    res = std::monostate{};
    NSCHECK(obj.getElement(makePath("(0010,0010)"), res, false, &evr) == somi::data::object::morFound);
    NSCHECK(evr == EVR_PN);

    // пустой элемент -> morEmpty
    {
        somi::data::object empty(new DcmDataset(), nullptr, nullptr, true);
        NSCHECK(empty.setElement(DCM_PatientName, "").good());
        res = std::monostate{};
        NSCHECK(empty.getElement(DCM_PatientName, res) == somi::data::object::morEmpty);
    }

    // отсутствующий тег -> morNotFound
    res = std::monostate{};
    NSCHECK(obj.getElement(DCM_AccessionNumber, res) == somi::data::object::morNotFound);

    return 0;
}

NSTEST(ObjectMultiValue)
{
    somi::data::object obj(new DcmDataset(), nullptr, nullptr, true);
    NSCHECK(obj.setElement("(0008,0008)", "ORIGINAL\\SECONDARY").good());

    std::vector<std::string> vals;

    // чтение всех значений по DcmTag
    vals.clear();
    NSCHECK(obj.getElementAsStrings(vals, DCM_ImageType).good());
    NSCHECK(vals.size() == 2);
    NSCHECK(vals[0] == "ORIGINAL");
    NSCHECK(vals[1] == "SECONDARY");

    // чтение всех значений по Path
    vals.clear();
    NSCHECK(obj.getElementAsStrings(vals, makePath("(0008,0008)")).good());
    NSCHECK(vals.size() == 2);

    // чтение всех значений по строковому пути
    vals.clear();
    NSCHECK(obj.getElementAsStrings(vals, "(0008,0008)").good());
    NSCHECK(vals.size() == 2);

    // свойства элемента
    auto e = obj.getElement(makePath("(0008,0008)"));
    NSCHECK(e.get() != nullptr);
    NSCHECK(e->getVM() == 2);
    NSCHECK(e->isLeaf());
    NSCHECK(e->getName() == "(0008,0008)");
    NSCHECK(e->getGTag() == 0x0008);
    NSCHECK(e->getETag() == 0x0008);
    NSCHECK(e->getEVR() == EVR_CS);
    NSCHECK(e->getTag() == DcmTag(0x0008, 0x0008));
    NSCHECK(e->getLength() > 0);

    // количество элементов в наборе данных
    NSCHECK(obj.getNumElements(somi::dicom::Path()) == 1);

    return 0;
}

NSTEST(ObjectSequence)
{
    somi::data::object obj(new DcmDataset(), nullptr, nullptr, true);

    // создание вложенной последовательности
    NSCHECK(obj.setElement("(0008,1115)[0].(0008,1150)", "1.2.840.10008.5.1.4.1.1.7").good());
    NSCHECK(obj.setElement("(0008,1115)[0].(0008,1155)", "1.2.3.4.5.6.7").good());
    NSCHECK(obj.setElement("(0008,1115)[1].(0008,1150)", "1.2.840.10008.5.1.4.1.1.88").good());

    // существование узлов пути
    NSCHECK(obj.checkExists(makePath("(0008,1115)")));
    NSCHECK(obj.checkExists(makePath("(0008,1115)[0].(0008,1150)")));
    NSCHECK(obj.checkExists(makePath("(0008,1115)[1].(0008,1150)")));
    NSCHECK(!obj.checkExists(makePath("(0008,1115)[2].(0008,1150)")));

    // количество элементов в последовательности
    NSCHECK(obj.getNumElements(makePath("(0008,1115)")) == 2);

    // чтение значения внутри item (позиция по умолчанию -1 = всё значение)
    std::string sv;
    NSCHECK(obj.getElementAsString(sv, makePath("(0008,1115)[1].(0008,1150)")).good());
    NSCHECK(sv == "1.2.840.10008.5.1.4.1.1.88");

    // узел-последовательность без номера элемента недоступен как element
    NSCHECK(obj.getElement(makePath("(0008,1115)")) == nullptr);

    // элемент-лист внутри последовательности
    auto leafElem = obj.getElement(makePath("(0008,1115)[0].(0008,1150)"));
    NSCHECK(leafElem.get() != nullptr);
    NSCHECK(leafElem->isLeaf());

    // удаление всей последовательности по пути
    NSCHECK(obj.removeElement(makePath("(0008,1115)")).good());
    NSCHECK(!obj.checkExists(makePath("(0008,1115)")));

    // удаление отдельного тега внутри item
    somi::data::object sq(new DcmDataset(), nullptr, nullptr, true);
    NSCHECK(sq.setElement("(0008,1115)[0].(0008,1150)", "SOP1").good());
    DcmObject* removed = nullptr;
    NSCHECK(sq.removeElement(makePath("(0008,1115)[0].(0008,1150)"), &removed).good());
    NSCHECK(removed != nullptr);
    delete removed;
    NSCHECK(!sq.checkExists(makePath("(0008,1115)[0].(0008,1150)")));

    return 0;
}

NSTEST(ObjectRemove)
{
    somi::data::object obj(new DcmDataset(), nullptr, nullptr, true);
    obj.setElement(DCM_PatientName, "Bender");
    obj.setElement(DCM_PatientID, "ID1");
    obj.setElement(DCM_AccessionNumber, "ACC1");

    NSCHECK(obj.getNumElements(somi::dicom::Path()) == 3);

    // первый элемент в отсортированном наборе данных - (0008,0050)
    auto first = obj.getElement(0u);
    NSCHECK(first.get() != nullptr);
    NSCHECK(first->getName() == "(0008,0050)");

    // удаление по порядковому номеру
    DcmObject* removed = nullptr;
    NSCHECK(obj.removeElement(0, &removed).good());
    NSCHECK(removed != nullptr);
    delete removed;
    NSCHECK(obj.getNumElements(somi::dicom::Path()) == 2);
    NSCHECK(!obj.checkExists(DcmTag(0x0008, 0x0050)));
    NSCHECK(obj.checkExists(DcmTag(0x0010, 0x0010)));

    // удаление по строковому пути
    DcmObject* r2 = nullptr;
    NSCHECK(obj.removeElement("(0010,0020)", &r2).good());
    NSCHECK(r2 != nullptr);
    delete r2;
    NSCHECK(!obj.checkExists(DcmTag(0x0010, 0x0020)));
    NSCHECK(obj.checkExists(DcmTag(0x0010, 0x0010)));

    // удаление несуществующего элемента
    NSCHECK(obj.removeElement(makePath("(0010,0020)")).bad());

    // пустой объект - удаление невозможно
    somi::data::object empty;
    NSCHECK(empty.removeElement(0).bad());

    return 0;
}

NSTEST(ObjectUids)
{
    somi::data::object obj(new DcmDataset(), nullptr, nullptr, true);
    obj.setElement(DCM_SOPInstanceUID, "1.2.3.4.5.6.7");
    obj.setElement(DCM_SeriesInstanceUID, "1.2.3.4.5.6.8");
    obj.setElement(DCM_StudyInstanceUID, "1.2.3.4.5.6.9");

    NSCHECK(obj.getInstanceUid() == "1.2.3.4.5.6.7");
    NSCHECK(obj.getSeriesInstanceUid() == "1.2.3.4.5.6.8");
    NSCHECK(obj.getStudyInstanceUid() == "1.2.3.4.5.6.9");

    // пустой объект
    somi::data::object empty;
    NSCHECK(empty.getInstanceUid().empty());
    NSCHECK(empty.getSeriesInstanceUid().empty());
    NSCHECK(empty.getStudyInstanceUid().empty());

    return 0;
}

NSTEST(ObjectBinary)
{
    // бинарные данные через setElement (OB) и getAsBytes
    {
        somi::data::object obj(new DcmDataset(), nullptr, nullptr, true);
        const std::string bin("\x01\x02\x03\x04", 4);
        NSCHECK(obj.setElement("(5555,0010)", bin, EVR_OB).good());

        auto e = obj.getElement(makePath("(5555,0010)"));
        NSCHECK(e.get() != nullptr);
        NSCHECK(e->getLength() == 4);

        std::string bytes;
        NSCHECK(e->getAsBytes(bytes, -1).good());
        NSCHECK(bytes.size() == 4);
        NSCHECK(bytes == bin);
    }

    // setPixelData
    {
        somi::data::object obj(new DcmDataset(), nullptr, nullptr, true);
        Uint8 pix[4] = { 0x10, 0x20, 0x30, 0x40 };
        NSCHECK(obj.setPixelData("(7FE0,0010)", pix, 4, EXS_LittleEndianExplicit, EVR_OB).good());

        auto e = obj.getElement(makePath("(7FE0,0010)"));
        NSCHECK(e.get() != nullptr);
        NSCHECK(e->getLength() == 4);
        NSCHECK(e->getEVR() == EVR_OB);
        NSCHECK(e->getElement() != nullptr);

        Uint8* b = nullptr;
        NSCHECK(e->getElement()->getUint8Array(b).good());
        NSCHECK(b != nullptr);
        NSCHECK(b[0] == 0x10 && b[1] == 0x20 && b[2] == 0x30 && b[3] == 0x40);
    }

    return 0;
}

NSTEST(ObjectSerialize)
{
    somi::data::object obj(new DcmDataset(), nullptr, nullptr, true);
    obj.setElement(DCM_PatientName, "Bender^Bending^Rodriguez");
    obj.setElement(DCM_PatientID, "ID42");

    // текстовое представление
    std::string ts = obj.toString();
    NSCHECK(ts.find("(0010,0010)") != std::string::npos);
    NSCHECK(ts.find("Bender^Bending^Rodriguez") != std::string::npos);

    // запись в XML
    const std::string xmlFile = "dataobj_test.xml";
    NSCHECK(obj.writeXML(xmlFile));
    {
        std::ifstream in(xmlFile);
        NSCHECK(in.good());
        std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        NSCHECK(content.find("<file-format>") != std::string::npos);
        NSCHECK(content.find("0010,0010") != std::string::npos);
    }
    std::remove(xmlFile.c_str());

    // запись в DICOM-файл и чтение обратно
    const std::string dcmFile = "dataobj_test.dcm";
    NSCHECK(obj.writeDicom(dcmFile, false).good());
    NSCHECK(obj.writeDicomWithCurrentTransferSyntax(dcmFile).good());

    somi::data::object loaded;
    NSCHECK(loaded.readDicom(dcmFile, true).good());
    NSCHECK(loaded.getElementAsString(DCM_PatientName, 0) == "Bender^Bending^Rodriguez");
    NSCHECK(loaded.getElementAsString(DCM_PatientID, 0) == "ID42");
    std::remove(dcmFile.c_str());

    // запись пустым именем -> ошибка
    NSCHECK(obj.writeDicom("", false).bad());

    return 0;
}

NSTEST(ObjectMetaInfo)
{
    somi::data::object obj(new DcmFileFormat(), nullptr, true);
    NSCHECK(obj.getMeta() != nullptr);

    // группа 0002 уходит в meta-header
    NSCHECK(obj.setElement("(0002,0010)", "1.2.840.10008.1.2.1").good());
    NSCHECK(obj.checkExists(DcmTag(0x0002, 0x0010)));

    std::string ts;
    NSCHECK(obj.getElementAsString(ts, DcmTag(0x0002, 0x0010)).good());
    NSCHECK(ts == "1.2.840.10008.1.2.1");

    // элементы набора данных продолжают работать
    NSCHECK(obj.setElement(DCM_PatientName, "Bender").good());
    NSCHECK(obj.getElementAsString(DCM_PatientName, 0) == "Bender");

    return 0;
}

NSTEST(ObjectCopyMove)
{
    // глубокое копирование при копирующем конструкторе
    {
        somi::data::object src(new DcmDataset(), nullptr, nullptr, true);
        src.setElement(DCM_PatientName, "Bender");

        somi::data::object copy(src);
        NSCHECK(copy.getDset() != nullptr);
        NSCHECK(copy.getDset() != src.getDset());

        copy.setElement(DCM_PatientName, "Changed");
        NSCHECK(copy.getElementAsString(DCM_PatientName, 0) == "Changed");
        NSCHECK(src.getElementAsString(DCM_PatientName, 0) == "Bender");
    }

    // перемещение передаёт владение
    {
        somi::data::object copy(new DcmDataset(), nullptr, nullptr, true);
        copy.setElement(DCM_PatientName, "Bender");

        // cppcheck-suppress accessMoved
        somi::data::object moved(std::move(copy));
        // cppcheck-suppress accessMoved
        NSCHECK(moved.getElementAsString(DCM_PatientName, 0) == "Bender");
        // обращение к перемещённому объекту намеренно проверяется в тесте
        // cppcheck-suppress accessMoved
        NSCHECK(copy.getDset() == nullptr);  // NOLINT(clang-analyzer-cplusplus.Move)
    }

    // оператор присваивания - глубокая копия
    {
        somi::data::object src(new DcmDataset(), nullptr, nullptr, true);
        src.setElement(DCM_PatientName, "Bender");

        somi::data::object assigned;
        assigned = src;
        NSCHECK(assigned.getElementAsString(DCM_PatientName, 0) == "Bender");
        NSCHECK(assigned.getDset() != src.getDset());
    }

    return 0;
}

NSTEST(ObjectAttach)
{
    somi::data::object src(new DcmDataset(), nullptr, nullptr, true);
    src.setElement(DCM_PatientName, "Bender");

    somi::data::object dst;
    somi::data::object* ret = dst.attach(src);

    NSCHECK(ret == &dst);
    NSCHECK(dst.getDset() == src.getDset());
    NSCHECK(!dst.getFreeAtExit());
    NSCHECK(dst.getElementAsString(DCM_PatientName, 0) == "Bender");

    // изменение через прикреплённый объект видно в источнике
    dst.setElement(DCM_PatientName, "Changed");
    NSCHECK(src.getElementAsString(DCM_PatientName, 0) == "Changed");

    return 0;
}

NSTEST(ObjectDsi)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());
    NSCHECK(dsi.add("patient_name", "Doe^John"));
    NSCHECK(dsi.add("study_size", 1024));
    NSCHECK(dsi.add64("big_value", int64_t(1234567890123LL)));
    NSCHECK(dsi.add(0x00100010, "Doe^John"));

    // объект поверх dsi-дерева (без владения)
    somi::data::object obj(&dsi);
    NSCHECK(obj.getDSI(false) == &dsi);

    somi::data::object::get_result_type res;

    // именованные строковые поля
    res = std::monostate{};
    NSCHECK(obj.getDsiNamedElement("patient_name", res) == somi::data::object::morFound);
    NSCHECK(std::holds_alternative<std::string>(res) && std::get<std::string>(res) == "Doe^John");

    // именованные целочисленные поля (с @ в начале пути)
    res = std::monostate{};
    NSCHECK(obj.getDsiNamedElement("@study_size", res) == somi::data::object::morFound);
    NSCHECK(std::holds_alternative<int64_t>(res) && std::get<int64_t>(res) == 1024);

    // именованные int64 поля
    res = std::monostate{};
    NSCHECK(obj.getDsiNamedElement("big_value", res) == somi::data::object::morFound);
    NSCHECK(std::holds_alternative<int64_t>(res) && std::get<int64_t>(res) == int64_t(1234567890123LL));

    // отсутствующее поле
    res = std::monostate{};
    NSCHECK(obj.getDsiNamedElement("missing", res) == somi::data::object::morNotFound);

    // доступ к DICOM-тегам через пути
    NSCHECK(obj.checkExists(DcmTag(0x0010, 0x0010)));
    NSCHECK(!obj.checkExists(DcmTag(0x0010, 0x0020)));
    std::string strRes;
    NSCHECK(obj.getElementAsString(strRes, DcmTag(0x0010, 0x0010)).good());
    NSCHECK(strRes == "Doe^John");

    // getDSI(true) возвращает копию
    somi::dsi::node* cp = obj.getDSI(true);
    NSCHECK(cp != nullptr);
    NSCHECK(cp != &dsi);
    NSCHECK(cp->findString(0x00100010) == "Doe^John");
    delete cp;

    // getDSI(true) из DcmDataset-объекта
    somi::data::object dobj(new DcmDataset(), nullptr, nullptr, true);
    dobj.setElement(DCM_PatientName, "Bender");
    somi::dsi::node* d2 = dobj.getDSI(true);
    NSCHECK(d2 != nullptr);
    NSCHECK(d2->findString(0x00100010) == "Bender");
    delete d2;

    return 0;
}

NSTEST(ObjectDsiIterate)
{
    somi::dsi::node dsi(somi::dsi::item_type_t::MAP);
    NSCHECK(dsi.create());

    // объект поверх dsi-дерева (без владения)
    somi::data::object obj(&dsi);
    NSCHECK(obj.getDSI(false) == &dsi);

    CHECK_NOTHROW_COND(obj.setElement("ReferencedImageSequence[0].ReferencedSOPClassUID", "1.2.1").good());
    CHECK_NOTHROW_COND(obj.setElement("ReferencedImageSequence[0].ReferencedSOPInstanceUID", "1.2.1.1").good());
    CHECK_NOTHROW_COND(obj.setElement("ReferencedImageSequence[1].ReferencedSOPClassUID", "1.2.2").good());
    CHECK_NOTHROW_COND(obj.setElement("ReferencedImageSequence[1].ReferencedSOPInstanceUID", "1.2.2.1").good());
    CHECK_NOTHROW_COND(obj.setElement("ReferencedImageSequence[2].ReferencedSOPClassUID", "1.2.3").good());
    CHECK_NOTHROW_COND(obj.setElement("ReferencedImageSequence[2].ReferencedSOPInstanceUID", "1.2.3.1").good());
    CHECK_NOTHROW_COND(obj.setElement("ReferencedImageSequence[2].ReferencedFileID", "FILE-123").good());

    NSDIAG(obj.toString());
    NSCHECK(obj.getNumElements() == 1);
    NSCHECK(obj.getNumElements("ReferencedImageSequence") == 3);
    NSCHECK(obj.getNumElements("ReferencedImageSequence[*]") == 3);
    NSCHECK(obj.getNumElements("ReferencedImageSequence[0]") == 2);
    NSCHECK(obj.getNumElements("ReferencedImageSequence[1]") == 2);
    NSCHECK(obj.getNumElements("ReferencedImageSequence[2]") == 3);

    return 0;
}
