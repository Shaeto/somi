%# шаблон генерации класса конфигурационной таблицы СОМИ
% use genutils;
% my ($schemas) = @_;
% use POSIX qw(strftime);
<%
  # в данном шаблоне нас интересует только одна схема
  my $schema = $schemas->[0];

  # получаем название записи из идентификатора схемы
  my $table_id = $schema->{ '$id' };
  $table_id =~ s/^.*\/([^\/]+)$/$1/g;
  my $entry_id = ucfirst ($table_id =~ s/Table$/Entry/gr);

  # инициализируем инструменты
  my $gt = genutils->new($entry_id);

  my $entry_header_name = lc $entry_id;
  my $entry_class_name = ucfirst $entry_id;

  # список требуемых заголовков
  my %includes;

  my $base_class_name;
  if (exists($schema->{ 'class' })) {
    $base_class_name = $schema->{ 'class' };
    # TODO: вынести информацию обо всех внешних классах в отдельную таблицу используемую всеми шаблонизаторами !
    if ($base_class_name eq 'somi::props::Classes::CertificateTable') {
      $includes{'somi/properties/classes/certificatetable.h'} = 2;
    } elsif ($base_class_name eq 'somi::props::Classes::CryptoKeyTable') {
      $includes{'somi/properties/classes/cryptokeytable.h'} = 2;
    }
  } else {
    my $index_class_name = (($schema->{ 'idType' } // '') eq 'uuid') ? 'UUIDIndex' : 'NumericIndex';
    $base_class_name = "Table<$entry_class_name, $index_class_name>";
    $includes{'somi/properties/table.h'} = 2;
    $includes{"somi/properties/$entry_header_name.h"} = 2;
  }

  my $table_class_name = ucfirst $table_id;

  my $header_define_id = 'NSSOMI_PROPERTIES_' . uc($table_id) . '_H';

  # берем список свойств записи
  my $props = $schema->{ properties } // {};

  # список полей объявленных уникальными
  my $uniqueKeys = $schema->{ 'uniqueKeys' } // [];

%>#ifndef <%= $header_define_id %>
#define <%= $header_define_id %>

/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

% foreach my $header (sort { my $c = $includes{$a} <=> $includes{$b}; return ($c == 0) ? ($a cmp $b) : $c } keys %includes) {
%   if ($includes{$header} == 1) {
#include <<%= $header %>>
%   } else {
#include <<%= $header %>>
%   }
% }

% if (scalar(@$uniqueKeys)) {
#include <boost/bimap.hpp>
#include <boost/bimap/unordered_set_of.hpp>
% }
namespace somi
{

namespace props
{

class <%= $table_class_name %> : public <%= $base_class_name %>
{
public:
    static constexpr std::string_view urn()
    {
        return "urn:somi:prop:table:<%= $table_id %>";
    }
<%
  for my $pn (@$uniqueKeys) {
    my $prop = $props->{ $pn };
    next unless defined($prop);
    my $type = $gt->get_property_cpp_type($pn, $gt->get_property_type($props->{ $pn }));
    my $prop_name = $gt->get_property_name($pn);
    my $uk_map_name = $prop_name . '_indexes_';
    my $getter_name = 'getBy' . ucfirst($gt->get_method_name($pn));
%>
    inline OFCondition <%= $getter_name %>(const <%= $type %>& value, const std::function<void(const index_type&, const entry_type&)>& reader) const
    {
        auto it = <%= $uk_map_name %>.left.find(value);
        if (it == <%= $uk_map_name %>.left.end())
            return EC_PropEntryNotFound;
        return get(it->second, reader);
    }
<%
  }
%>
protected:
    OFCondition init(entry_type& entry) override;

    OFCondition validate(const index_type& index, const entry_type& entry) override;
% if (scalar(@$uniqueKeys)) {
    inline void eventLoad(const index_type& index, const entry_type& entry, const EntryMeta& entry_meta) override
    {
        <%= $base_class_name %>::eventLoad(index, entry, entry_meta);
<%
  for my $pn (@$uniqueKeys) {
    my $prop = $props->{ $pn };
    next unless defined($prop);
    my $prop_name = $gt->get_property_name($pn);
    my $uk_map_name = $prop_name . '_indexes_';
%>
        <%= $uk_map_name %>.insert(<%= $prop_name %>_bimap::value_type(entry.<%= $prop_name %>, index));
<%
  }
%>
    }

    inline void eventAdd(const index_type& index, const entry_type& entry, const EntryMeta& entry_meta) override
    {
        <%= $base_class_name %>::eventAdd(index, entry, entry_meta);
<%
  for my $pn (@$uniqueKeys) {
    my $prop = $props->{ $pn };
    next unless defined($prop);
    my $prop_name = $gt->get_property_name($pn);
    my $uk_map_name = $prop_name . '_indexes_';
%>
        <%= $uk_map_name %>.insert(<%= $prop_name %>_bimap::value_type(entry.<%= $prop_name %>, index));
<%
  }
%>
    }

    inline void eventSet(const index_type& index, const entry_type& entry, const EntryMeta& entry_meta) override
    {
        <%= $base_class_name %>::eventSet(index, entry, entry_meta);
<%
  for my $pn (@$uniqueKeys) {
    my $prop = $props->{ $pn };
    next unless defined($prop);
    my $prop_name = $gt->get_property_name($pn);
    my $uk_map_name = $prop_name . '_indexes_';
%>
        {
            auto it = <%= $uk_map_name %>.right.find(index);
            if (it != <%= $uk_map_name %>.right.end()) {
                <%= $uk_map_name %>.right.replace_data(it, entry.<%= $prop_name %>);
            }
        }
<%
  }
%>
    }

    inline void eventUpdate(const index_type& index, const entry_type& entry, const entry_type::ChangeMask& change_mask, const EntryMeta& entry_meta) override
    {
        <%= $base_class_name %>::eventUpdate(index, entry, change_mask, entry_meta);
<%
  for my $pn (@$uniqueKeys) {
    my $prop = $props->{ $pn };
    next unless defined($prop);
    my $prop_name = $gt->get_property_name($pn);
    my $uk_map_name = $prop_name . '_indexes_';
%>
        if (change_mask.test(entry_type::FieldIndex::<%= ucfirst $prop_name %>)) {
            auto it = <%= $uk_map_name %>.right.find(index);
            if (it != <%= $uk_map_name %>.right.end()) {
                <%= $uk_map_name %>.right.replace_data(it, entry.<%= $prop_name %>);
            }
        }
<%
  }
%>
    }

    inline void eventRemove(const index_type& index, const entry_type& entry, const EntryMeta& entry_meta) override
    {
        <%= $base_class_name %>::eventRemove(index, entry, entry_meta);
<%
  for my $pn (@$uniqueKeys) {
    my $prop = $props->{ $pn };
    next unless defined($prop);
    my $prop_name = $gt->get_property_name($pn);
    my $uk_map_name = $prop_name . '_indexes_';
%>
        <%= $uk_map_name %>.right.erase(index);
<%
  }
%>
    }
% }
% if (scalar(@$uniqueKeys)) {
private:
<%
  for my $pn (@$uniqueKeys) {
    my $prop = $props->{ $pn };
    next unless defined($prop);
    my $type = $gt->get_property_cpp_type($pn, $gt->get_property_type($props->{ $pn }));
    my $prop_name = $gt->get_property_name($pn);
    my $uk_map_name = $prop_name . '_indexes_';
%>
    using <%= $prop_name %>_bimap = boost::bimap<boost::bimaps::unordered_set_of<<%= $type %>>, boost::bimaps::unordered_set_of<index_type>>;
    <%= $prop_name %>_bimap <%= $uk_map_name %>;
<%
  }
%>
% }
};

}
}
#endif // <%= $header_define_id %>