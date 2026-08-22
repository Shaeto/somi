/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Copyright 2026 Evgeny Sabelskiy <evgeny.sabelskiy@yandex.ru>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <somi/conformance.h>
#include <dcmtk/dcmnet/assoc.h>
#include <somi/properties/aeaclentry.h>

namespace SomiDicomConformance
{

OFCondition Handler::iteratePresentationContexts(
    // cppcheck-suppress constParameterReference
    T_ASC_Parameters& params,
    const std::function<bool(DUL_PRESENTATIONCONTEXT*)>&) const
{
    return EC_NotYetImplemented;
}


DefaultHandlerSCU::DefaultHandlerSCU()
{
}

OFCondition DefaultHandlerSCU::accept(
    T_ASC_Parameters& params, somi::props::AeACLEntry::AccessMode mode, bool acceptUnknownClassesAsStorage) const
{
    return EC_NotYetImplemented;
}

DefaultHandlerSCP::DefaultHandlerSCP()
{
}

OFCondition DefaultHandlerSCP::accept(
    T_ASC_Parameters& params, somi::props::AeACLEntry::AccessMode mode, bool acceptUnknownClassesAsStorage) const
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
