%# шаблон генерации структуры записи конфигурационной таблицы СОМИ
% use genutils;
% my ($schemas) = @_;
% use POSIX qw(strftime);
% use Time::Piece;
<%
  # в данном шаблоне нас интересует только одна схема
  my $schema = $schemas->[0];

  # получаем название записи из идентификатора схемы
  my $table_id = $schema->{ '$id' };
  $table_id =~ s/^.*\/([^\/]+)$/$1/g;
  my $entry_id = ucfirst ($table_id =~ s/Table$/Entry/gr);

  my $entry_class_name = ucfirst $entry_id;

  # инициализируем инструменты
  my $gt = genutils->new($entry_id);

  my $header_define_id = 'NSSOMI_PROPERTIES_' . uc($entry_id) . '_H';

  # берем список свойств записи
  my $props = $schema->{ properties };

  # и список требуемых полей
  my $required = $schema->{ required } // [];

  # сортировать свойства будем по имени
  my @properties = sort { $a cmp $b } keys %$props;

  # список требуемых заголовков
  my %includes;

  # проходим свойства и, в зависимости от их типов, дополняем список заголовков
  foreach my $pn (@properties) {
    next if $props->{ $pn }->{ hide };

    my ($form, $type, $subtype) = $gt->get_property_type($props->{ $pn });

    if ($form eq 'scalar') {
        if ($subtype =~ /Address/) {
          $includes{'somi/net/address.h'} = 2;
        } elsif ($subtype eq 'somi::condition::Interpreter') {
          $includes{'somi/conditions/interpreter.h'} = 2;
        } elsif ($subtype eq 'somi::action::Interpreter') {
          $includes{'somi/action/interpreter.h'} = 2;
        } elsif ($subtype eq 'somi::util::ScheduleCron') {
          $includes{'somi/utils/schedule.h'} = 2;
        } elsif ($subtype eq 'somi::crypto::PBKDF2_HMAC_String') {
          $includes{'somi/crypto/pbkdf2hmacstr.h'} = 2;
        } elsif ($subtype eq 'somi::access::Scope') {
          $includes{'somi/auth/access.h'} = 2;
        } elsif ($subtype eq 'uint64' || $subtype eq 'int64') {
          $includes{'cstdint'} = 1;
        } elsif ($type eq 'string') {
          if ($subtype eq 'enum') {
            $includes{'string_view'} = 1;
            $includes{'optional'} = 1;
          } elsif ($subtype eq 'datetime') {
            $includes{'ctime'} = 1;
          } else {
            $includes{'string'} = 1;
          }
        } elsif ($type eq 'integer') {
          if ($subtype eq 'timestamp') {
            $includes{'ctime'} = 1;
          }
        } elsif ($type eq 'somi::props::Dicom::SyntaxConfiguration') {
          $includes{'somi/properties/dicom/syntaxconf.h'} = 2;
        }
    } elsif ($form eq 'array') {
      $includes{'vector'} = 1;

      if ($subtype =~ /Address/) {
        $includes{'somi/net/address.h'} = 2;
      } elsif ($subtype eq 'somi::condition::Interpreter') {
        $includes{'somi/conditions/interpreter.h'} = 2;
      } elsif ($subtype eq 'somi::action::Interpreter') {
        $includes{'somi/action/interpreter.h'} = 2;
      } elsif ($subtype eq 'somi::util::ScheduleCron') {
        $includes{'somi/utils/schedule.h'} = 2;
      } elsif ($subtype eq 'somi::crypto::PBKDF2_HMAC_String') {
        $includes{'somi/crypto/pbkdf2hmacstr.h'} = 2;
      } elsif ($subtype eq 'somi::access::Scope') {
        $includes{'somi/auth/access.h'} = 2;
      } elsif ($subtype eq 'string') {
        $includes{'string'} = 1;
      }
    } elsif ($form eq 'map') {
      if ($type eq 'somi::props::Dicom::SyntaxConfiguration') {
        $includes{'somi/properties/dicom/syntaxconf.h'} = 2;
      } else {
        $includes{'unordered_map'} = 1;
        if ($subtype eq 'string') {
          $includes{'string'} = 1;
        } elsif ($subtype eq 'string-array') {
          $includes{'string'} = 1;
          $includes{'vector'} = 1;
        } elsif ($subtype eq 'string-set') {
          $includes{'string'} = 1;
          $includes{'set'} = 1;
        }
      }
    }
  }

  # значения свойств по умолчанию
  my %defaults;
  foreach my $pn (@properties) {
      my ($form, $type, $subtype) = $gt->get_property_type($props->{ $pn });

      my $default = $props->{ $pn }->{default};

      if (!defined($default)) {
        if ($type eq 'string') {
          if ($subtype eq 'enum') {
          # если поле типа enum то нужно взять по умолчанию хоть что-то
          # иначе при чтении из хранилища запись не пройдет валидацию
          # вообще это признак ошибки в модели
            $default = $props->{ $pn }->{enum}->[0] if (exists($props->{ $pn }->{enum}));
          } elsif ($subtype eq 'datetime') {
            $default = '1970-01-01T00:00:00+00:00';
          } elsif ($subtype eq 'int64') {
            $default = '0';
          } elsif ($subtype eq 'uint64') {
            $default = '0';
          }
        } elsif ($type eq 'integer') {
          $default = '0';
        } elsif ($type eq 'numeric') {
          $default = '0';
        }
      }

      next unless defined($default) && (length($default) || $subtype eq 'enum');

      if ($type eq 'string') {
        if ($subtype eq 'enum') {
          $defaults{$pn} = $entry_id . '::' . $gt->get_property_enum_type_name($pn) . '::' . $gt->get_property_enum_name($default);
        } elsif ($subtype eq 'datetime') {
          # убираем двоеточие в зоне если есть
          $default =~ s/:(\d{2})$/$1/;
          $defaults{$pn} = Time::Piece->strptime($default, '%FT%T%z')->epoch;
        } elsif ($subtype eq 'int64') {
          $defaults{$pn} = $default;
        } elsif ($subtype eq 'uint64') {
          $defaults{$pn} = $default;
        } elsif (length($subtype)) {
          $defaults{$pn} = $gt->get_property_cpp_type($pn, $gt->get_property_type($props->{ $pn })) . "(\"$default\")";
        } else {
          $defaults{$pn} = "\"$default\"";
        }
      } elsif ($type eq 'integer') {
        if ($subtype eq 'timestamp') {
          $defaults{$pn} = $default;
        } else {
          $defaults{$pn} = $default;
        }
      } elsif ($type eq 'boolean') {
        $defaults{$pn} = $default ? 'true' : 'false';
      } else {
        $defaults{$pn} = $default;
      }
  }
%>#ifndef <%= $header_define_id %>
#define <%= $header_define_id %>

/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include <bitset>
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

class <%= $entry_class_name %> {
% my $start_public;
% foreach my $pn (@properties) {
%   next if $props->{ $pn }->{ hide };
%   my ($form, $type, $subtype) = $gt->get_property_type($props->{ $pn });
%   if ($type eq 'string' && $subtype eq 'enum') {
%     if (!$start_public) {
public:
%       $start_public = 1;
%     }
%     my $enum_name = $gt->get_property_enum_type_name($pn);
      enum class <%= $enum_name %> {
%     my $enums = scalar(@{$props->{ $pn }->{ enum }});
%     for (my $i = 0; $i < $enums; $i++) {
%       my $en = $gt->get_property_enum_name($props->{ $pn }->{ enum }->[ $i ]);
          <%= $en %><%= ($i < ($enums - 1)) ? ',' : '' %>
%     }
      };
%   }
% }
% foreach my $pn (@properties) {
%   next if $props->{ $pn }->{ hide };
%   my ($form, $type, $subtype) = $gt->get_property_type($props->{ $pn });
%   if ($type eq 'string' && $subtype eq 'enum') {
static constexpr std::optional<<%= $gt->get_property_enum_type_name($pn) %>> <%= $gt->get_property_enum_type_name($pn) %>_from_string_view(std::string_view value)
{
%     my $enums = scalar(@{$props->{ $pn }->{ enum }});
%     for (my $i = 0; $i < $enums; $i++) {
%       if ($i == 0) {
    if (value == "<%= $props->{ $pn }->{ enum }->[ $i ] %>") {
%       } else {
    } else if (value == "<%= $props->{ $pn }->{ enum }->[ $i ] %>") {
%       }
        return <%= $entry_class_name %>::<%= $gt->get_property_enum_type_name($pn) %>::<%= $gt->get_property_enum_name($props->{ $pn }->{ enum }->[ $i ]) %>;
%       if ($i == ($enums - 1)) {
    }
    return std::nullopt;
%       }
%     }
}

static constexpr std::string_view <%= $gt->get_property_enum_type_name($pn) %>_to_string_view(<%= $gt->get_property_enum_type_name($pn) %> value)
{
    using namespace std::literals;

    switch (value) {
%  for (my $i = 0; $i < $enums; $i++) {
    case <%= $entry_class_name %>::<%= $gt->get_property_enum_type_name($pn) %>::<%= $gt->get_property_enum_name($props->{ $pn }->{ enum }->[ $i ]) %>:
        return "<%= $props->{ $pn }->{ enum }->[ $i ] %>"sv;
%  }
    }
    return ""sv; // to suppress warning
}
%   }
% }
public:
    struct FieldIndex {
% my $field_index = 0;
% foreach my $pn (@properties) {
%   next if $props->{ $pn }->{ hide };
        static inline constexpr size_t <%= ucfirst $gt->get_property_name($pn) %> = <%= $field_index++ %>;
% }
        static inline constexpr size_t count = <%= $field_index %>;
    };

    using ChangeMask = std::bitset<FieldIndex::count>;

    // временная защита, если количество полей станет > 64 нужно переделывать инициализацию all_fields_mask
    static_assert(FieldIndex::count <= 64, "Error: FieldIndex::count must be <= 64!");
    static inline constexpr ChangeMask all_fields_mask = ChangeMask((FieldIndex::count >= 64) ? ~0ULL : (1ULL << FieldIndex::count) - 1);

    template<size_t FieldIdx, typename T, typename U>
    constexpr void set_and_track(T& field, U&& new_value, ChangeMask& mask) {
        if (field != new_value) {
            field = std::forward<U>(new_value);
            mask.set(FieldIdx);
        }
    }

    // переносит или копирует из entry все поля отмеченные в change_mask
    template<typename TE>
    void update(ChangeMask& dest_change_mask, TE&& src_entry, const typename TE::ChangeMask& src_change_mask)
      requires std::same_as<std::remove_cvref_t<TE>, <%= $entry_class_name %>>
    {
% foreach my $pn (@properties) {
%   next if $props->{ $pn }->{ hide };
      if (src_change_mask.test(FieldIndex::<%= ucfirst $gt->get_property_name($pn) %>)) {
        if constexpr (std::is_lvalue_reference_v<TE> || std::is_trivially_copyable_v<decltype(<%= $gt->get_property_name($pn) %>)>) {
          <%= $gt->get_property_name($pn) %> = src_entry.<%= $gt->get_property_name($pn) %>;
        } else {
          <%= $gt->get_property_name($pn) %> = std::move(src_entry.<%= $gt->get_property_name($pn) %>);
        }
        dest_change_mask.set(FieldIndex::<%= ucfirst $gt->get_property_name($pn) %>);
      }
% }
    }
public:
    <%= $entry_class_name %>()
%   my $init_count = 0;
%   for(my $i = 0; $i < scalar(@properties); $i++) {
%     my $pn = $properties[$i];
%     next if $props->{ $pn }->{ hide };
%     if (exists($defaults{$pn})) {
        <%= ($init_count == 0 ? ':' : ',') . ' ' . $gt->get_property_name($pn) . '(' . $defaults{$pn} . ')' %>
%       $init_count++;
%     }
%   }
    {
    }
<% foreach my $pn (@properties) {
     next if $props->{ $pn }->{ hide };
     my $type = $gt->get_property_cpp_type($pn, $gt->get_property_type($props->{ $pn }));
%>
    <%= $type %> <%= $gt->get_property_name($pn) %>;
% }
};

}
}
#endif // <%= $header_define_id %>