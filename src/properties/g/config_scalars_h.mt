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

    my ($form, $type, $subtype, $class) = $gt->get_property_type($props->{ $pn });
    my $cpp_type = $gt->get_property_cpp_type($pn, $form, $type, $subtype, $class);

    if ($type eq 'address') {
      $includes{'somi/net/address.h'} = 2;
    } elsif ($type eq 'string') {
      if ($subtype eq 'enum') {
        $includes{'string_view'} = 1;
      } elsif ($subtype eq 'datetime') {
        $includes{'ctime'} = 1;
      } elsif ($cpp_type eq 'somi::props::SomiUpTime') {
        $includes{'somi/properties/uptime.h'} = 2;
      } elsif ($cpp_type eq 'somi::props::SysUpTime') {
        $includes{'somi/properties/uptime.h'} = 2;
      } elsif ($cpp_type eq 'somi::props::HardwareID') {
        $includes{'somi/properties/machine.h'} = 2;
      } elsif ($cpp_type eq 'somi::props::StorageBasePath') {
        $includes{'somi/properties/storage.h'} = 2;
      } else {
        $includes{'string'} = 1;
      }
    } elsif ($type eq 'somi::props::Dicom::SyntaxConfiguration') {
        $includes{'somi/properties/dicom/syntaxconf.h'} = 2;
    } elsif ($type eq 'integer') {
      if ($subtype eq 'timestamp') {
        $includes{'ctime'} = 1;
      }
    }
    if ($subtype eq 'uint64_t') {
      $includes{'cstdint'} = 1;
    }
  }

  $includes{'string_view'} = 1;

  # значения свойств по умолчанию
  my %defaults;
  foreach my $pn (@properties) {
    my $ext_class = $props->{ $pn }->{class};

    my ($form, $type, $subtype) = $gt->get_property_type($props->{ $pn });

    if (exists($props->{ $pn }->{default})) {
      my $default = $props->{ $pn }->{default};

      if (!defined($default)) {
        if ($type eq 'string') {
          if ($subtype eq 'enum') {
          # если поле типа enum то нужно взять по умолчанию хоть что-то
          # иначе при чтении из хранилища запись не пройдет валидацию
          # вообще это признак ошибки в модели
            $default = $props->{ $pn }->{enum}->[0] if (exists($props->{ $pn }->{enum}));
          } elsif ($subtype eq 'datetime') {
            $default = '0';
          } elsif ($subtype eq 'int64') {
            $default = '0';
          } elsif ($subtype eq 'uint64') {
            $default = '0';
          }
        } elsif ($type eq 'integer') {
          $default = '0';
        } elsif ($type eq 'number') {
          $default = '0';
        }
      }

      next unless defined($default) && length($default);

      if ($type eq 'string') {
        if ($subtype eq 'enum') {
          $defaults{$pn} = $gt->get_property_enum_type_name($pn) . '::' . $gt->get_property_enum_name($default);
        } elsif ($subtype eq 'datetime') {
# todo: convert default date to time_t
          $defaults{$pn} = $default;
        } elsif ($subtype eq 'int64') {
          $defaults{$pn} = $default;
        } elsif ($subtype eq 'uint64') {
          $defaults{$pn} = $default;
        } elsif ( length($subtype) ) {
          $defaults{$pn} = "\"$default\""; # $gt->get_property_cpp_type($pn, $gt->get_property_type($props->{ $pn })) . "(\"$default\")";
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
    } else {
      my ($form, $type, $subtype) = $gt->get_property_type($props->{ $pn });

      if ($form eq 'scalar') {
        if ($type eq 'string') {
          if ( $ext_class && length($subtype) ) {
            $defaults{$pn} = ""; # $gt->get_property_cpp_type($pn, $gt->get_property_type($props->{ $pn })) . "(\"\")";
          } elsif ($subtype eq 'datetime') {
            $defaults{$pn} = 0;
          } elsif ($subtype eq 'int64') {
            $defaults{$pn} = 0;
          } elsif ($subtype eq 'uint64') {
            $defaults{$pn} = 0;
          } elsif ($subtype ne 'enum') {
            $defaults{$pn} = "\"\"";
          }
        } elsif ($type eq 'boolean') {
          $defaults{$pn} = 'false';
        } else {
          $defaults{$pn} = 0;
        }
      }
    }
  }
%>/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#ifndef NSSOMI_PROPERTIES_SCALARS_H
#define NSSOMI_PROPERTIES_SCALARS_H

% foreach my $header (sort { my $c = $includes{$a} <=> $includes{$b}; return ($c == 0) ? ($a cmp $b) : $c } keys %includes) {
%   if ($includes{$header} == 1) {
#include <<%= $header %>>
%   } else {
#include <<%= $header %>>
%   }
% }

#include <somi/properties/scalar.h>

namespace somi
{

namespace props
{
<% foreach my $pn (@properties) {
     next if $props->{ $pn }->{ hide };

     my ($form, $type, $subtype, $class) = $gt->get_property_type($props->{ $pn });
     my $cpp_type = $gt->get_property_cpp_type($pn, $form, $type, $subtype, $class);

     my $ext_class = $cpp_type eq $class;

     my $scalar_class_name = ucfirst($pn) . 'Scalar';
     my $storage_class_name = $ext_class ? $cpp_type : ucfirst($pn) . 'Prop';
     my $property_name = ucfirst($pn) . 'Prop';

     if (1 || !$ext_class) {
%>class <%= $property_name %> {
%   if ($type eq 'string' && $subtype eq 'enum') {
public:
%     my $enum_name = $gt->get_property_enum_type_name($pn);
      enum class <%= $enum_name %> {
%     my $enums = scalar(@{$props->{ $pn }->{ enum }});
%     for (my $i = 0; $i < $enums; $i++) {
%       my $en = $gt->get_property_enum_name($props->{ $pn }->{ enum }->[ $i ]);
          <%= $en %><%= ($i < ($enums - 1)) ? ',' : '' %>
%     }
      };
%   }
public:
    <%= $property_name %>()
%   if (exists($defaults{$pn})) {
        : <%= "$pn(" . $defaults{$pn} . ")" %>
%   }
    {
    }

    using value_type = <%= $cpp_type %>;

    <%= $property_name %>(value_type value_)
        : <%= "$pn(std::move(value_))" %>
    {
    }

% if (!$ext_class) {
    bool operator==(const value_type& value_) const {
        return <%= $pn %> == value_;
    }
    bool operator==(const <%= $property_name %>& other) const {
        return <%= $pn %> == other.<%= $pn %>;
    }
% }
    value_type <%= $pn %>;
};
%    }

class <%= $scalar_class_name %>: public Scalar<<%= $property_name %>>
{
public:
    static constexpr std::string_view urn()
    {
        return "urn:somi:prop:scalar:<%= $pn %>";
    }
};

% }
}
}
#endif // NSSOMI_PROPERTIES_SCALARS_H