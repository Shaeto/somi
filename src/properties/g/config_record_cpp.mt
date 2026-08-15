%# шаблон генерации c++ кода обслуживания данных записи конфигурационной таблицы СОМИ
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

  my $entry_header_name = lc $entry_id;
  my $entry_class_name = ucfirst $entry_id;

  # инициализируем инструменты
  my $gt = genutils->new($entry_id);

  # берем список свойств записи
  my $props = $schema->{ properties };

  # и список требуемых полей
  my $required = $schema->{ required } // [];

  # сортировать свойства будем по имени
  my @properties = sort { $a cmp $b } keys %$props;

  # список требуемых заголовков
  my %includes = ("somi/properties/${entry_header_name}.h" => 2);
%>
/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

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
  # проходим свойства и для перечислений генерируем преобразователи
  foreach my $pn (@properties) {
    next if $props->{ $pn }->{ hide };

    my ($form, $type, $subtype) = $gt->get_property_type($props->{ $pn });

    if ($type eq 'string') {
      if ($subtype eq 'enum') {
%><%
      }
    }
  }
%>
}
}