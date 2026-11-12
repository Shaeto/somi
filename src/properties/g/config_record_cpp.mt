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

namespace {
template<typename TE>
void update_impl(<%= $entry_class_name %>& dest, <%= $entry_class_name %>::ChangeMask& dest_change_mask, TE&& src_entry, const <%= $entry_class_name %>::ChangeMask& src_change_mask) {
% foreach my $pn (@properties) {
%   next if $props->{ $pn }->{ hide };
      if (src_change_mask.test(<%= $entry_class_name %>::FieldIndex::<%= ucfirst $gt->get_property_name($pn) %>)) {
        dest.<%= $gt->get_property_name($pn) %> = std::forward<TE>(src_entry).<%= $gt->get_property_name($pn) %>;
        dest_change_mask.set(<%= $entry_class_name %>::FieldIndex::<%= ucfirst $gt->get_property_name($pn) %>);
      }
% }
}
}

void <%= $entry_class_name %>::update(<%= $entry_class_name %>::ChangeMask& dest_change_mask, const <%= $entry_class_name %>& src_entry, const <%= $entry_class_name %>::ChangeMask& src_change_mask)
{
    update_impl(*this, dest_change_mask, src_entry, src_change_mask);
}

void <%= $entry_class_name %>::update(<%= $entry_class_name %>::ChangeMask& dest_change_mask, <%= $entry_class_name %>&& src_entry, const <%= $entry_class_name %>::ChangeMask& src_change_mask)
{
    update_impl(*this, dest_change_mask, std::move(src_entry), src_change_mask);
}

}
}
