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

#ifndef NSSOMI_DICOM_CONFORMANCE_H
#define NSSOMI_DICOM_CONFORMANCE_H

#include <somi/dicom/syntax.h>
#include <unordered_map>

namespace somi
{

namespace dicom
{

class Conformance : public SyntaxConfiguration
{
public:
    Conformance();

    bool init();

    /** проверка поддерживает ли комплексная конфигурация указанный SOP класс
     *  текущий объект является полной базой которая описывает конфигурацию
     *  а ref указывает на конфигурацию которая может "выключить" весь класс
     *  или переопределить его список синтаксисов
     * @param ref       - in, конфигурация классов и синтаксисов
     * @param class_uid - in, строка, идентификатор SOP класса
     * @return результат проверки поддерживается ли указанный SOP класс
     */
    bool supported(const SyntaxConfiguration& ref, const std::string& class_uid) const;

    /** проверка поддерживает ли комплексная конфигурация указанный синтаксис класса
     *  текущий объект является полной базой которая описывает конфигурацию
     *  а ref указывает на конфигурацию которая может "выключить" весь класс
     *  или переопределить его список синтаксисов
     * @param ref       - in, конфигурация классов и синтаксисов
     * @param class_uid - in, строка, идентификатор SOP класса
     * @param xfer_uid - in, строка, идентификатор синтаксиса передачи данных
     * @return результат проверки поддерживается ли указанный SOP класс
     */
    bool supported(const SyntaxConfiguration& ref, const std::string& class_uid, const std::string& xfer_uid) const;

    template<typename OnSupported, typename OnDisabled>
        requires std::invocable<OnSupported&, const std::string&, const TransferSyntaxArray&>
        && std::invocable<OnDisabled&, const std::string&>
    bool supported(const SyntaxConfiguration& ref,
        const std::string& class_uid,
        OnSupported&& cb_supported,
        OnDisabled&& cb_disabled) const
    {
        const auto& ref_conf = ref.conf();
        auto ref_it = ref_conf.find(class_uid);
        if (ref_it != ref_conf.end())
        {
            // берем статус поддержки класса из ссылочной конфигурации
            if (!ref_it->first.enabled())
            {
                // класс выключен в ссылочной конфигурации
                cb_disabled(class_uid);
                return false;
            }
            // поддерживается в ссылочной
            cb_supported(class_uid, ref_it->second);
            return true;
        }

        // ок, в ссылочном конфиге класс неизвестен, проверяем в базовом
        const auto& base_conf = conf();
        auto base_it = base_conf.find(class_uid);
        if (base_it == base_conf.end())
            // в базовом неизвестен
            return false;

        if (!base_it->first.enabled())
        {
            // класс выключен в базовой конфигурации
            cb_disabled(class_uid);
            return false;
        }

        // поддреживается в базовой
        cb_supported(class_uid, base_it->second);
        return true;
    }

protected:
private:
};

class SomiConformanceSCU : public Conformance
{
public:
    SomiConformanceSCU();

protected:
private:
};

class SomiConformanceSCP : public Conformance
{
public:
    SomiConformanceSCP();

protected:
private:
};

// получить ссылку на базовую конфигурацию DICOM SCU
const Conformance& getSomiDefaultConformanceSCU();

// получить ссылку на базовую конфигурацию DICOM SCP
const Conformance& getSomiDefaultConformanceSCP();

/** инициализация базовых конфигураций
 *  ВНИМАНИЕ! этот метод обязательно нужно вызывать
 *  при инициализации приложения ДО того как начнут возникать
 *  конкурентные вызовы getSomiDefaultConformanceXXX
 */
bool InitSOMIDefaultConformance();

}
}
#endif  // NSSOMI_DICOM_CONFORMANCE_H