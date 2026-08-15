%# шаблон генерации кода класса конфигурационной таблицы СОМИ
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

  my $table_class_name = ucfirst $table_id;
  my $table_header_name = lc $table_class_name;

  # список полей для проверки записи на уникальность в пределах таблицы
  my $uniqueKeys = $schema->{ 'uniqueKeys' } // [];

  # берем список свойств записи
  my $props = $schema->{ properties };

  # и список требуемых полей
  my $required = $schema->{ required } // [];

  # сортировать свойства будем по имени
  my @properties = sort { $a cmp $b } keys %$props;

  # список требуемых заголовков
  my %includes;

  my $base_class_name;
  if (exists($schema->{ 'class' })) {
    $base_class_name = $schema->{ 'class' };
  } else {
    my $index_class_name = (($schema->{ 'idType' } // '') eq 'uuid') ? 'UUIDIndex' : 'NumericIndex';
    $base_class_name = "Table<$entry_class_name, $index_class_name>";
  }

  # проходим свойства и, в зависимости от обстоятельств, дополняем список заголовков
  foreach my $pn (@properties) {
    next if $props->{ $pn }->{ hide };

    my $init = $props->{ $pn }->{ init } // '';

    if ($init eq 'guid') {
      $includes{'somi/utils/utils.h'} = 2;
    } elsif ($init eq 'time') {
      $includes{'ctime'} = 1;
    }
  }
%>/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include <somi/properties/<%= $table_header_name %>.h>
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

OFCondition <%= $table_class_name %>::init(entry_type& entry)
{
    bool changed = false;
    OFCondition cond = <%= $base_class_name %>::init(entry);
    if (cond.bad())
        return cond;
%  foreach my $pn (@properties) {
%    next if $props->{ $pn }->{ hide };
%    my $prop_name = $gt->get_property_name($pn);
%    my $init = $props->{ $pn }->{ init } // '';
%    if ($init eq 'guid') {
    if (entry.<%= $prop_name %>.size() == 0) {
        entry.<%= $prop_name %> = createGUID();
        changed = true;
    }
%    } elsif ($init eq 'time') {
    if (entry.<%= $prop_name %> == 0) {
        entry.<%= $prop_name %> = std::time(nullptr);
        changed = true;
    }
%    }
%  }
    // cppcheck-suppress knownConditionTrueFalse
    return changed ? EC_PropEntryChanged : cond;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"

OFCondition <%= $table_class_name %>::validate(const index_type& index, const entry_type& entry)
{
% if (scalar(@$uniqueKeys)) {
    bool not_unique_ = false;
    getEach_nolock([index, &entry, &not_unique_](const index_type& index2, const entry_type& entry2)->bool {
            if (index == index2)
                return true;
%  foreach my $key (@$uniqueKeys) {
%    my $prop_name = $gt->get_property_name($key);
            if (entry.<%= $prop_name %> == entry2.<%= $prop_name %>) {
                not_unique_ = true;
                return false;
            }
%  }
            return true;
    });
    return not_unique_ ? EC_PropTableDuplicatedEntry : EC_Normal;
% } else {
    return EC_Normal;
% }
}
#pragma GCC diagnostic pop

}
}