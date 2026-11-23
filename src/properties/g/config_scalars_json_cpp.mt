% use genutils;
% my ($schemas, $args) = @_;
% use POSIX qw(strftime);
<%
  # в данном шаблоне нас интересует только одна схема
  my $schema = $schemas->[0];

  # инициализируем инструменты
  my $gt = genutils->new();

  # берем список скаляров
  my $props = $schema->{ properties };

  # сортировать скаляры будем по имени
  my @properties = sort { $a cmp $b } keys %$props;

  # список требуемых заголовков
  my %includes;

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

#include <somi/properties/json_scalar.h>
#include <somi/properties/json_scalars.h>

% foreach my $header (sort { my $c = $includes{$a} <=> $includes{$b}; return ($c == 0) ? ($a cmp $b) : $c } keys %includes) {
%   if ($includes{$header} == 1) {
#include <<%= $header %>>
%   } else {
#include <<%= $header %>>
%   }
% }

namespace somi
{

namespace props
{
<%
  foreach my $pn (@properties) {
    next if $props->{ $pn }->{ hide };

    my ($form, $type, $subtype) = $gt->get_property_type($props->{ $pn });
    my $cpp_type = $gt->get_property_cpp_type($pn, $form, $type, $subtype);

    my $ext_class = $cpp_type eq ($props->{ $pn }->{ class } // '');

    my $scalar_class_name = ucfirst($pn) . 'Scalar';
    my $storage_class_name = $ext_class ? $cpp_type : ucfirst($pn) . 'Prop';

    if ($type eq 'string') {
      if ($subtype eq 'enum') {
%>
static bool <%= $storage_class_name %>_<%= $gt->get_property_enum_type_name($pn) %>_from_string_view(std::string_view value_, <%= $storage_class_name %>::<%= $gt->get_property_enum_type_name($pn) %>& e)
{
%     my $enums = scalar(@{$props->{ $pn }->{ enum }});
%     for (my $i = 0; $i < $enums; $i++) {
%       if ($i == 0) {
    if (value_ == "<%= $props->{ $pn }->{ enum }->[ $i ] %>") {
%       } else {
    } else if (value_ == "<%= $props->{ $pn }->{ enum }->[ $i ] %>") {
%       }
        e = <%= $storage_class_name %>::<%= $gt->get_property_enum_type_name($pn) %>::<%= $gt->get_property_enum_name($props->{ $pn }->{ enum }->[ $i ]) %>;
%       if ($i == ($enums - 1)) {
    } else
        return false;
%       }
%     }
    return true;
}

static std::string_view <%= $storage_class_name %>_<%= $gt->get_property_enum_type_name($pn) %>_to_string_view(<%= $storage_class_name %>::<%= $gt->get_property_enum_type_name($pn) %> value_)
{
    using namespace std::literals;

    switch (value_) {
%  for (my $i = 0; $i < $enums; $i++) {
    case <%= $storage_class_name %>::<%= $gt->get_property_enum_type_name($pn) %>::<%= $gt->get_property_enum_name($props->{ $pn }->{ enum }->[ $i ]) %>:
        return "<%= $props->{ $pn }->{ enum }->[ $i ] %>"sv;
%  }
    }
    return ""sv; // to suppress warning
}
<%
      }
    }
  }

  foreach my $pn (@properties) {
    next if $props->{ $pn }->{ hide };

    my ($form, $type, $subtype, $class) = $gt->get_property_type($props->{ $pn });
    my $cpp_type = $gt->get_property_cpp_type($pn, $form, $type, $subtype, $class);

    my $ext_class = $cpp_type eq $class;

    my $scalar_class_name = ucfirst($pn) . 'Scalar';
    my $storage_class_name = $ext_class ? $cpp_type : ucfirst($pn) . 'Prop';
    my $property_name = ucfirst($pn) . 'Prop';
%>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"

OFCondition from_json(const Json::Value& value_, <%= $property_name %>& result, bool storage_operation)
{
    try {
        if (value_.type() == Json::nullValue)
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, "scalar <%= $pn %> has invalid type");
%  if ($form eq 'scalar') {
%    if ($type eq 'string') {
        if (!value_.isString())
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "scalar <%= $pn %> has invalid type");
%      if ($subtype eq 'enum') {
         <%= $storage_class_name %>::<%= $gt->get_property_enum_type_name($pn) %> <%= $pn %>;
         if (!<%= $storage_class_name %>_<%= $gt->get_property_enum_type_name($pn) %>_from_string_view(value_.asCString(), <%= $pn %>))
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "scalar <%= $pn %> has invalid value");
%       if ($ext_class) {
         result.<%= $pn %>.set(<%= $pn %>);
%       } else {
         result.<%= $pn %> = <%= $pn %>;
%       }
%      } elsif ($subtype eq 'datetime') {
         std::time_t <%= $pn %>;
         if (value_.isNull()) {
         <%= $pn %> = static_cast<std::time_t>(0);
         } else {
         std::string <%= $pn %>_str = value_.asCString();
         if (!date8601_to_epoch(<%= $pn %>, <%= $pn %>_str))
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "scalar <%= $pn %> is invalid datetime");
         }
%       if ($ext_class) {
         result.<%= $pn %>.set(<%= $pn %>);
%       } else {
         result.<%= $pn %> = <%= $pn %>;
%       }
%      } elsif ($subtype eq 'int64') {
         std::string <%= $pn %> = value_.asString();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
%        if ($ext_class) {
          result.<%= $pn %>.set(std::stoll(<%= $pn %>));
%        } else {
          result.<%= $pn %> = std::stoll(<%= $pn %>);
%        }
%      } elsif ($subtype eq 'uint64') {
         std::string <%= $pn %> = value_.asString();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
%        if ($ext_class) {
          result.<%= $pn %>.set(std::stoull(<%= $pn %>));
%        } else {
          result.<%= $pn %> = std::stoull(<%= $pn %>);
%        }
%      } elsif ($cpp_type eq 'somi::crypto::PBKDF2_HMAC_String') {
        std::string <%= $pn %> = c.asString();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
        if (storage_operation) {
          result.<%= $pn %> = <%= $cpp_type %>(<%= $pn %>);
        } else {
          // cppcheck-suppress knownConditionTrueFalse
          if (!<%= $pn %>.empty())
            result.<%= $pn %> = <%= $cpp_type %>("sha256", 600000, 32, <%= $pn %>);
        }
%      } else {
         std::string <%= $pn %> = value_.asString();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
%       if ($ext_class) {
         result.<%= $pn %>.set(<%= $pn %>);
%       } else {
         result.<%= $pn %> = <%= $pn %>;
%       }
%      }
%    } elsif ($type eq 'boolean') {
        if (!value_.isBool())
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "scalar <%= $pn %> has invalid type");
%       if ($ext_class) {
         result.<%= $pn %>.set(value_.asBool());
%       } else {
         result.<%= $pn %> = value_.asBool();
%       }
%    } elsif ($cpp_type eq 'int') {
        int <%= $pn %> = value_.asInt();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
%       if ($ext_class) {
         result.<%= $pn %>.set(<%= $pn %>);
%       } else {
         result.<%= $pn %> = <%= $pn %>;
%       }
%    } elsif ($cpp_type eq 'unsigned int') {
        unsigned int <%= $pn %> = value_.asUInt();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
%       if ($ext_class) {
         result.<%= $pn %>.set(<%= $pn %>);
%       } else {
         result.<%= $pn %> = <%= $pn %>;
%       }
%    } elsif ($cpp_type eq 'int64_t') {
        int64_t <%= $pn %> = value_.asInt64();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
%       if ($ext_class) {
         result.<%= $pn %>.set(<%= $pn %>);
%       } else {
         result.<%= $pn %> = <%= $pn %>;
%       }
%    } elsif ($cpp_type eq 'uint64_t') {
        uint64_t <%= $pn %> = value_.asUInt64();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
%       if ($ext_class) {
         result.<%= $pn %>.set(<%= $pn %>);
%       } else {
         result.<%= $pn %> = <%= $pn %>;
%       }
%    } elsif ($cpp_type eq 'double') {
        double <%= $pn %> = value_.asDouble();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
%       if ($ext_class) {
         result.<%= $pn %>.set(<%= $pn %>);
%       } else {
         result.<%= $pn %> = <%= $pn %>;
%       }
%    } else {
        std::string <%= $pn %> = value_.asString();
<%= $gt->validate_property_ofcond($props, $pn, $form, $type, $subtype) %>
%       if ($ext_class) {
         result.<%= $pn %>.set(<%= $cpp_type %>(<%= $pn %>));
%       } else {
         result.<%= $pn %> = <%= $cpp_type %>(<%= $pn %>);
%       }
%    }
%  } elsif ($form eq 'array') {
        if (!value_.isArray())
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "scalar <%= $pn %> has invalid type");
        <%= $cpp_type %> <%= $pn %>;
        for (Json::ArrayIndex i = 0; i < value_.size(); i++) {
%    if ($subtype eq 'string') {
            <%= $pn %>.push_back(c[i].asString());
%    } else {
            <%= $pn %>.emplace_back(c[i].asString());
%    }
        }
%       if ($ext_class) {
         result.<%= $pn %>.set(<%= $pn %>);
%       } else {
         result.<%= $pn %> = <%= $pn %>;
%       }
%  } elsif ($form eq 'map') {
        if (!value_.isObject())
            return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, "property <%= $pn %> has invalid type");
        <%= $cpp_type %> <%= $pn %>;
%  if ($type eq 'string' || $type eq 'integer') {
        auto members = value_.getMemberNames();
        for (const auto & m : members) {
%    if ($subtype eq 'string') {
            <%= $pn %>.emplace(m, value_[m].asString());
%    } elsif ($subtype eq 'string-array') {
            const Json::Value& strings = value_[m];
            if (strings.isArray()) {
                for (Json::ArrayIndex j = 0; j < strings.size(); j++) {
                    <%= $pn %>[m].push_back(strings[j].asString());
                }
            } else
                <%= $pn %>[m].push_back(strings.asString());
%    } elsif ($subtype eq 'string-set') {
            const Json::Value& strings = value_[m];
            if (strings.isArray()) {
                for (Json::ArrayIndex j = 0; j < strings.size(); j++) {
                    <%= $pn %>[m].insert(strings[j].asString());
                }
            } else
                <%= $pn %>[m].insert(strings.asString());
%    } else {
            <%= $pn %>.insert(m, value_[m].asInt());
%    }
        }
%       if ($ext_class) {
         result.<%= $pn %>.set(<%= $pn %>);
%       } else {
         result.<%= $pn %> = <%= $pn %>;
%       }
%  } else {
        OFCondition class_from_json_rc = somi::props::from_json(value_, <%= $pn %>, storage_operation);
        if (class_from_json_rc.bad())
            return class_from_json_rc;
        result.<%= $pn %> = <%= $pn %>;
%  }
%  }
    } catch (const std::exception & e) {
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, e.what());
    }

    return EC_Normal;
}
#pragma GCC diagnostic pop

Json::Value to_json(const <%= $property_name %>& s)
{
    Json::Value r;
<%
  my $fn;
  if ($ext_class) {
    $fn = "$pn.get()";
  } else {
    $fn = "$pn";
  }
%>
% if ($form eq 'scalar') {
%   if ($type eq 'string') {
%     if ($subtype eq 'enum') {
    r = std::string(<%= $storage_class_name %>_<%= $gt->get_property_enum_type_name($pn) %>_to_string_view(s.<%= $fn %>));
%     } elsif ($cpp_type eq 'int64_t') {
    r = std::to_string(s.<%= $fn %>);
%     } elsif ($cpp_type eq 'uint64_t') {
    r = std::to_string(s.<%= $fn %>);
%     } else {
    r = s.<%= $fn %>;
%     }
%   } elsif ($type eq 'boolean') {
    r = s.<%= $fn %>;
%   } elsif ($cpp_type eq 'int') {
    r = s.<%= $fn %>;
%   } elsif ($cpp_type eq 'unsigned int') {
    r = s.<%= $fn %>;
%   } elsif ($cpp_type eq 'int64_t') {
    r = s.<%= $fn %>;
%   } elsif ($cpp_type eq 'uint64_t') {
    r = s.<%= $fn %>;
%   } elsif ($cpp_type eq 'double') {
    r = s.<%= $fn %>;
%   } elsif ($cpp_type eq 'std::time_t') {
    if (s.<%= $fn %>) {
        r = epoch2local8601_str(s.<%= $fn %>);
    } else {
        r = Json::nullValue;
    }
%   } else {
    r = (std::string(s.<%= $fn %>).c_str();
%   }
% } elsif ($form eq 'array') {
    {
        Json::Value ar = Json::arrayValue;
        for (const auto & n : s.<%= $fn %>) {
%    if ($type eq 'string' || $type eq 'address') {
            ar.append(std::string(n));
%    } else {
            ar.append(n);
%    }
        }
        r = ar;
    }
% } elsif ($form eq 'map') {
%   if ($type eq 'string' || $type eq 'integer') {
    {
        Json::Value obj = Json::objectValue;
        for (const auto & [key_, value_] : s.<%= $fn %>) {
%    if ($subtype eq 'string') {
            obj[key_] = value;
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
        r = obj;
    }
%   } else {
    r = to_json(s.<%= $pn %>, true);
%   }
%  }
    return r;
}
% }
<%
  foreach my $pn (@properties) {
    next if $props->{ $pn }->{ hide };

    my ($form, $type, $subtype, $class) = $gt->get_property_type($props->{ $pn });
    my $cpp_type = $gt->get_property_cpp_type($pn, $form, $type, $subtype, $class);

    my $ext_class = $cpp_type eq ($props->{ $pn }->{ class } // '');

    my $scalar_class_name = ucfirst($pn) . 'Scalar';
    my $storage_class_name = $ext_class ? $cpp_type : ucfirst($pn) . 'Prop';
    my $property_name = ucfirst($pn) . 'Prop';
%>

Json::Value to_json(const <%= $property_name %>& s, const ScalarMeta& m)
{
    Json::Value value_ = Json::objectValue;
    ScalarMeta_to_json(value_, m);
    value_["urn"] = std::string{<%= $scalar_class_name %>::urn()};
    value_["value"] = to_json(s);
    return value_;
}

OFCondition from_json(const Json::Value& node, <%= $scalar_class_name %>& scalar, bool storage_operation)
{
    if (!node.isObject())
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidType, OF_error, "scalar node has invalid type");

    try {
        OFCondition cond;
        if (storage_operation) {
            cond = scalar.initMeta([storage_operation, &node](<%= $property_name %>& s, ScalarMeta& m) {
              OFCondition cond_ = from_json(node["value"], s, storage_operation);
              if (cond_.bad())
                  throw std::invalid_argument(std::string("scalar value : ") + cond_.text());
              cond_ = ScalarMeta_from_json(node, m);
              if (cond_.bad())
                  throw std::invalid_argument(std::string("scalar meta : ") + cond_.text());
            });
        } else {
            cond = scalar.setMeta([storage_operation, &node](<%= $property_name %>& s, ScalarMeta& m) {
              OFCondition cond_ = from_json(node["value"], s, storage_operation);
              if (cond_.bad())
                  throw std::invalid_argument(std::string("scalar value : ") + cond_.text());
              cond_ = ScalarMeta_from_json(node, m);
              if (cond_.bad())
                  throw std::invalid_argument(std::string("scalar meta : ") + cond_.text());
            });
        }

        if (cond.bad()) {
            return cond;
        }
    } catch (const std::exception & e) {
        return makeOFCondition(OFM_somiprops, EPropCond_InvalidValue, OF_error, e.what());
    }
    return EC_Normal;
}

Json::Value to_json(const <%= $scalar_class_name %>& scalar)
{
    Json::Value value_;
    scalar.getMeta([&value_](const <%= $property_name %>& s, const ScalarMeta& m) {
        value_ = Json::objectValue;
        ScalarMeta_to_json(value_, m);
        value_["urn"] = std::string{<%= $scalar_class_name %>::urn()};
        value_["value"] = to_json(s);
    });

    return value_;
}
% }
}
}