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

#include <somi/conformance.h>
#include <dcmtk/dcmnet/assoc.h>
#include <somi/properties/aeaclentry.h>

namespace SomiDicomConformance
{

OFCondition Handler::iteratePresentationContexts(
    // cppcheck-suppress constParameterReference
    [[maybe_unused]] T_ASC_Parameters& params,
    [[maybe_unused]] const std::function<bool(DUL_PRESENTATIONCONTEXT*)>&) const
{
    return EC_NotYetImplemented;
}


DefaultHandlerSCU::DefaultHandlerSCU()
{
}

OFCondition DefaultHandlerSCU::accept(
    [[maybe_unused]] T_ASC_Parameters& params, [[maybe_unused]] somi::props::AeACLEntry::AccessMode mode, [[maybe_unused]] bool acceptUnknownClassesAsStorage) const
{
    return EC_NotYetImplemented;
}

DefaultHandlerSCP::DefaultHandlerSCP()
{
}

OFCondition DefaultHandlerSCP::accept(
    T_ASC_Parameters& params, [[maybe_unused]] somi::props::AeACLEntry::AccessMode mode, [[maybe_unused]] bool acceptUnknownClassesAsStorage) const
{
    OFCondition cond = EC_Normal;

    // работаем с контекстами на уровне DUL - на уровне ASC в dcmtk неэффективная реализация для наших требований
    iteratePresentationContexts(params,
        [](const DUL_PRESENTATIONCONTEXT* pc) -> bool
        {
            // пропускаем контексты с чистой SCP ролью
            if (pc->proposedSCRole == DUL_SC_ROLE_SCP)
                return true;

            // DUL PC result поле можно сравнивать используя константы из assoc.h
            // пропускаем контексты в которых уже отказали, продолжаем работать с подтвержденными или еще не проверенными
            if (pc->result != ASC_P_NOTYETNEGOTIATED && pc->result != ASC_P_ACCEPTANCE)
                return true;
            /*
                        auto it_class = m_classes.find(pc->abstractSyntax);
                        if (it_class == m_classes.end())
                          // такого класса не знаем, оставляем на рассмотрение другим
                          return true;
            */
            // просим продолжать перечисление контекстов
            return true;
        });

    return cond;
}

}
