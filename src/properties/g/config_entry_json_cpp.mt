% use genutils;
% my ($schemas, $args) = @_;
% use POSIX qw(strftime);
<%
  # в данном шаблоне нас интересует только одна схема
  my $schema = $schemas->[0];

  # получаем название записи из идентификатора схемы
  my $table_id = $schema->{ '$id' };
  $table_id =~ s/^.*\/([^\/]+)$/$1/g;
  my $entry_id = ucfirst ($table_id =~ s/Table$/Entry/gr);

  my $entry_class_name = ucfirst $entry_id;
  my $entry_header_name = lc $entry_id;

  # инициализируем инструменты
  my $gt = genutils->new($entry_id);

  # берем список свойств записи
  my $props = $schema->{ properties };

  # и список требуемых полей
  my $required = $schema->{ required } // [];

  # сортировать свойства будем по имени
  my @properties = sort { $a cmp $b } keys %$props;

  # список требуемых заголовков
  my %includes;

  # если задан аудитор записей включаем его в список заголовков
  my $auditor = $schema->{ auditor } // '';

  if ($auditor eq 'somi::props::Auditors::UserAccount') {
    $includes{'somi/properties/auditors/useraccount.h'} = 2;
  } elsif ($auditor eq 'somi::props::Auditors::ClientAccount') {
    $includes{'somi/properties/auditors/clientaccount.h'} = 2;
  }

  # проходим свойства и, в зависимости от их типов, дополняем список заголовков
  foreach my $pn (@properties) {
    next if $props->{ $pn }->{ hide };

    my ($form, $type, $subtype) = $gt->get_property_type($props->{ $pn });

    if ($subtype eq 'datetime') {
      $includes{'somi/utils/utils.h'} = 2;
      next;
    }

    if ($type eq 'somi::props::Dicom::SyntaxConfiguration') {
      $includes{'somi/properties/dicom/json_syntaxconf.h'} = 2;
      next;
    }
  }
%>/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include <string>
#include <string_view>

% foreach my $header (sort { my $c = $includes{$a} <=> $includes{$b}; return ($c == 0) ? ($a cmp $b) : $c } keys %includes) {
%   if ($includes{$header} == 1) {
#include <<%= $header %>>
%   } else {
#include <<%= $header %>>
%   }
% }
#include <somi/properties/json_<%= $entry_header_name %>.h>

#include <somi/error.h>
#include <somi/properties/error.h>

namespace somi
{

namespace props
{
OFCondition from_json(const Json::Value& value_, <%= $entry_class_name %>& e, EntryReadMode mode)
{
    <%= $entry_class_name %>::ChangeMask change_mask;
    return from_json(value_, e, change_mask, mode);
}

OFCondition from_json(const Json::Value& value_, <%= $entry_class_name %>& e, <%= $entry_class_name %>::ChangeMask& change_mask, EntryReadMode mode)
{
    // not used for now
    // cppcheck-suppress variableScope
    bool require_all_rw_fields = false;

    if (!value_.isObject())
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, "JSON object is required");

    try {
        <%= $entry_class_name %>::ChangeMask r_change_mask;
        <%= $entry_class_name %> r = e;
%  foreach my $rpn (@$required) {
%   my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions($props->{$rpn});
%   if ($createAllowed && !$writeAllowed) {
      // cppcheck-suppress duplicateCondition
      if (mode == EntryReadMode::kStorage || mode == EntryReadMode::kAdd) {
%   } else {
%# оставляю для истории
%# изначально тут была еще проверка || kSet но потом я решил PUT разрешить работать как PATCH чтобы не умножать сущности
      // cppcheck-suppress duplicateCondition
      if (mode == EntryReadMode::kStorage || mode == EntryReadMode::kAdd) {
%   }
        if (value_["<%= $rpn %>"].type() == Json::nullValue)
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "Missing required property '<%= $rpn %>'");
      }
%  }

<%
  foreach my $pn (@properties) {
    next if $props->{ $pn }->{ hide };

    my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions($props->{$pn});
    my ($form, $type, $subtype, $class) = $gt->get_property_type($props->{ $pn });
    my $cpp_type = $gt->get_property_cpp_type($pn, $form, $type, $subtype, $class);
%>
    {
        const Json::Value& c = value_["<%= $pn %>"];
%   if (!$writeAllowed && !$createAllowed) {
        if (mode != EntryReadMode::kStorage && c.type() != Json::nullValue)
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "<%= $pn %> is read only property");
%   } elsif (!$createAllowed) {
        if (mode != EntryReadMode::kStorage && mode != EntryReadMode::kAdd && c.type() != Json::nullValue)
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "<%= $pn %> is create only property");
%   }
        if (c.type() != Json::nullValue) {
            r_change_mask.set(<%= $entry_class_name %>::FieldIndex::<%= ucfirst $gt->get_property_name($pn) %>);
%  if ($form eq 'scalar') {
%    if ($type eq 'string') {
%      if ($subtype eq 'enum') {
            if (!c.isString())
                return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "property <%= $pn %> has invalid type");
            auto <%= $gt->get_property_name($pn) %>_opt = <%= $entry_class_name %>::<%= $gt->get_property_enum_type_name($pn) %>_from_string_view(c.asCString());
            if (!<%= $gt->get_property_name($pn) %>_opt.has_value())
                return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "property <%= $pn %> has invalid value");
            r.<%= $gt->get_property_name($pn) %> = <%= $gt->get_property_name($pn) %>_opt.value();
%      } elsif ($subtype eq 'datetime') {
            if (c.isNull()) {
            r.<%= $gt->get_property_name($pn) %> = static_cast<std::time_t>(0);
            } else {
            if (!c.isString())
                return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "property <%= $pn %> has invalid type");
            std::string <%= $gt->get_property_name($pn) %>_str = c.asCString();
            std::time_t <%= $gt->get_property_name($pn) %>;
            if (!date8601_to_epoch(<%= $gt->get_property_name($pn) %>, <%= $gt->get_property_name($pn) %>_str))
                return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "property <%= $pn %> is invalid datetime");
            r.<%= $gt->get_property_name($pn) %> = <%= $gt->get_property_name($pn) %>;
            }
%      } elsif ($subtype eq 'int64') {
            std::string <%= $gt->get_property_name($pn) %> = c.asString();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = std::stoll(<%= $gt->get_property_name($pn) %>);
%      } elsif ($subtype eq 'uint64') {
            std::string <%= $gt->get_property_name($pn) %> = c.asString();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = std::stoull(<%= $gt->get_property_name($pn) %>);
%      } elsif ($cpp_type eq 'std::time_t') {
-- удалить ?
            std::string <%= $gt->get_property_name($pn) %> = c.asString();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = <%= $gt->get_property_name($pn) %>;
%      } elsif ($cpp_type eq 'somi::crypto::PBKDF2_HMAC_String') {
            std::string <%= $gt->get_property_name($pn) %> = c.asString();
            if (mode == EntryReadMode::kStorage) {
                r.<%= $gt->get_property_name($pn) %> = <%= $cpp_type %>(<%= $gt->get_property_name($pn) %>);
            } else {
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
                // cppcheck-suppress knownConditionTrueFalse
                if (!<%= $gt->get_property_name($pn) %>.empty())
                    r.<%= $gt->get_property_name($pn) %> = <%= $cpp_type %>("sha256", 600000, 32, <%= $gt->get_property_name($pn) %>);
            }
%      } elsif (length($cpp_type) && ($cpp_type ne 'std::string')) {
            std::string <%= $gt->get_property_name($pn) %> = c.asString();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = <%= $cpp_type %>(<%= $gt->get_property_name($pn) %>);
%      } else {
            std::string <%= $gt->get_property_name($pn) %> = c.asString();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = <%= $gt->get_property_name($pn) %>;
%      }
%    } elsif ($type eq 'boolean') {
            if (!c.isBool())
                return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "property <%= $pn %> has invalid type");
            r.<%= $gt->get_property_name($pn) %> = c.asBool();
%    } elsif ($cpp_type eq 'int') {
            int <%= $gt->get_property_name($pn) %> = c.asInt();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = <%= $gt->get_property_name($pn) %>;
%    } elsif ($cpp_type eq 'unsigned int') {
            unsigned int <%= $gt->get_property_name($pn) %> = c.asUInt();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = <%= $gt->get_property_name($pn) %>;
%    } elsif ($cpp_type eq 'int64_t') {
            int64_t <%= $gt->get_property_name($pn) %> = c.asInt64();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = <%= $gt->get_property_name($pn) %>;
%    } elsif ($cpp_type eq 'uint64_t') {
            uint64_t <%= $gt->get_property_name($pn) %> = c.asUInt64();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = <%= $gt->get_property_name($pn) %>;
%    } elsif ($cpp_type eq 'double') {
            double <%= $gt->get_property_name($pn) %> = c.asDouble();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = <%= $gt->get_property_name($pn) %>;
%    } elsif ($cpp_type eq 'std::time_t') {
            uint64_t <%= $gt->get_property_name($pn) %> = c.asUInt64();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = static_cast<std::time_t>(<%= $gt->get_property_name($pn) %>);
%    } else {
            std::string <%= $gt->get_property_name($pn) %> = c.asString();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
            r.<%= $gt->get_property_name($pn) %> = <%= $cpp_type %>(<%= $gt->get_property_name($pn) %>);
%    }
%  } elsif ($form eq 'array') {
            if (!c.isArray())
                return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "property <%= $pn %> has invalid type");
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype, 'c') %>
            r.<%= $gt->get_property_name($pn) %>.clear();
            for (Json::ArrayIndex i = 0; i < c.size(); i++) {
%    if ($subtype eq 'string') {
                r.<%= $gt->get_property_name($pn) %>.push_back(c[i].asString());
%    } else {
                r.<%= $gt->get_property_name($pn) %>.emplace_back(c[i].asString());
%    }
            }
%  } elsif ($form eq 'map') {
%  if ($type eq 'string' || $type eq 'integer') {
            if (!c.isObject())
                return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "property <%= $pn %> has invalid type");
            r.<%= $gt->get_property_name($pn) %>.clear();
            auto members = c.getMemberNames();
            for (const auto & m : members) {
%    if ($subtype eq 'string') {
                r.<%= $gt->get_property_name($pn) %>.emplace(m, c[m].asString());
%    } elsif ($subtype eq 'string-array') {
                const Json::Value& strings = c[m];
                if (strings.isArray()) {
                    for (Json::ArrayIndex j = 0; j < strings.size(); j++) {
                        r.<%= $gt->get_property_name($pn) %>[m].push_back(strings[j].asString());
                    }
                } else
                    r.<%= $gt->get_property_name($pn) %>[m].push_back(strings.asString());
%    } elsif ($subtype eq 'string-set') {
                const Json::Value& strings = c[m];
                if (strings.isArray()) {
                    std::set<std::string> set_items;
                    for (Json::ArrayIndex j = 0; j < strings.size(); j++) {
                        set_items.insert(strings[j].asString());
                    }
                    r.<%= $gt->get_property_name($pn) %>[m] = set_items;
                } else
                    r.<%= $gt->get_property_name($pn) %>[m].insert(strings.asString());
%    } else {
                r.<%= $gt->get_property_name($pn) %>.insert(m, c[m].asInt());
%    }
            }
%  } else {
            OFCondition class_from_json_rc = somi::props::from_json(c, r.<%= $gt->get_property_name($pn) %>, mode == EntryReadMode::kStorage);
            if (class_from_json_rc.bad())
                return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, (std::string("property <%= $pn %>: ") + class_from_json_rc.text()).c_str());
%  }
%  }
        } else {
            // cppcheck-suppress knownConditionTrueFalse
            if (require_all_rw_fields)
                return makeOFCondition(OFM_somiprops, EPropCond_MissingProperty, OF_error, "property <%= $pn %> is missing");
        }
    }
%   }
%   if (length($auditor)) {

    <%= $auditor %> auditor;

    OFCondition audit_rc = auditor.audit(value_, e, r, mode);

    if (audit_rc.bad())
        return audit_rc;

%   }
    e = std::move(r);
    change_mask = std::move(r_change_mask);

    } catch (const std::exception & ex) {
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, ex.what());
    }
    return EC_Normal;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"

Json::Value to_json(const <%= $entry_class_name %>& e, bool storage_operation)
{
    return to_json(e, <%= $entry_class_name %>::all_fields_mask, storage_operation);
}

Json::Value to_json(const <%= $entry_class_name %>& e, const <%= $entry_class_name %>::ChangeMask& fields_mask, bool storage_operation)
{
    Json::Value r = Json::objectValue;

<%
  foreach my $pn (@properties) {
    next if $props->{ $pn }->{ hide };

    my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions($props->{ $pn });
    my ($form, $type, $subtype) = $gt->get_property_type($props->{ $pn });
    my $cpp_type = $gt->get_property_cpp_type($pn, $form, $type, $subtype);

    my $ext_class = $cpp_type eq ($props->{ $pn }->{ class } // '');
%>
% if (!$readAllowed) {
%   next if ($props->{$pn}->{memOnly});
  if (storage_operation) {
% } elsif ($props->{$pn}->{memOnly}) {
  // cppcheck-suppress duplicateCondition
  if (!storage_operation) {
% }
  if (fields_mask.test(<%= $entry_class_name %>::FieldIndex::<%= ucfirst $gt->get_property_name($pn) %>)) {
% if ($form eq 'scalar') {
%   if ($type eq 'string') {
%     if ($subtype eq 'enum') {
    r["<%= $pn %>"] = std::string(<%= $entry_class_name %>::<%= $gt->get_property_enum_type_name($pn) %>_to_string_view(e.<%= $gt->get_property_name($pn) %>));
%     } elsif ($subtype eq 'datetime') {
    if (e.<%= $gt->get_property_name($pn) %>) {
        r["<%= $pn %>"] = epoch2local8601_str(e.<%= $gt->get_property_name($pn) %>);
    } else {
        r["<%= $pn %>"] = Json::nullValue;
    }
%     } elsif ($cpp_type eq 'int64_t') {
    r["<%= $pn %>"] = std::to_string(e.<%= $gt->get_property_name($pn) %>);
%     } elsif ($cpp_type eq 'uint64_t') {
    r["<%= $pn %>"] = std::to_string(e.<%= $gt->get_property_name($pn) %>);
%     } elsif ($ext_class) {
    r["<%= $pn %>"] = std::string(e.<%= $gt->get_property_name($pn) %>);
%     } else {
    r["<%= $pn %>"] = e.<%= $gt->get_property_name($pn) %>;
%     }
%   } elsif ($type eq 'boolean') {
    r["<%= $pn %>"] = e.<%= $gt->get_property_name($pn) %>;
%   } elsif ($cpp_type eq 'int') {
    r["<%= $pn %>"] = e.<%= $gt->get_property_name($pn) %>;
%   } elsif ($cpp_type eq 'unsigned int') {
    r["<%= $pn %>"] = e.<%= $gt->get_property_name($pn) %>;
%   } elsif ($cpp_type eq 'int64_t') {
    r["<%= $pn %>"] = e.<%= $gt->get_property_name($pn) %>;
%   } elsif ($cpp_type eq 'uint64_t') {
    r["<%= $pn %>"] = e.<%= $gt->get_property_name($pn) %>;
%   } elsif ($cpp_type eq 'double') {
    r["<%= $pn %>"] = e.<%= $gt->get_property_name($pn) %>;
%   } elsif ($cpp_type eq 'std::time_t') {
    r["<%= $pn %>"] = e.<%= $gt->get_property_name($pn) %>;
%   } else {
    r["<%= $pn %>"] = std::string(e.<%= $gt->get_property_name($pn) %>);
%   }
% } elsif ($form eq 'array') {
    {
        Json::Value ar = Json::arrayValue;
        for (const auto & n : e.<%= $gt->get_property_name($pn) %>) {
%    if ($type eq 'string' || $type eq 'address') {
            ar.append(std::string(n));
%    } else {
            ar.append(n);
%    }
        }
        r["<%= $pn %>"] = ar;
    }
% } elsif ($form eq 'map') {
    {
%  if ($type eq 'string' || $type eq 'integer') {
        Json::Value obj = Json::objectValue;
        for (const auto & [key_, value_] : e.<%= $gt->get_property_name($pn) %>) {
%    if ($subtype eq 'string') {
            obj[key_] = value_;
%    } elsif ($subtype eq 'string-array') {
            Json::Value ar = Json::arrayValue;
            for (const auto & s : value_) {
                ar.append(s);
            }
            obj[key_] = ar;
%    } elsif ($subtype eq 'string-set') {
            Json::Value ar = Json::arrayValue;
            for (const auto & s : value_) {
                ar.append(s);
            }
            obj[key_] = ar;
%    } else {
            obj[key_] = value_;
%    }
        }
        r["<%= $pn %>"] = obj;
%  } else {
        r["<%= $pn %>"] = to_json(e.<%= $gt->get_property_name($pn) %>, storage_operation);
%  }
    }
%  }
% if (!$readAllowed || $props->{$pn}->{memOnly}) {
  }
% }
  }
% }
    return r;
} // <%= $entry_class_name %>_to_json
#pragma GCC diagnostic pop

}
}