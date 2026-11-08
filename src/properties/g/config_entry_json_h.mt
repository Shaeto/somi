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

  my $header_define_id = 'NSSOMI_PROPERTIES_' . uc($entry_id) . '_JSON_H';
%>#ifndef <%= $header_define_id %>
#define <%= $header_define_id %>

/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include <dcmtk/ofstd/ofcond.h>
#include <json/value.h>

#include <somi/properties/entry.h>
#include <somi/properties/<%= $entry_header_name %>.h>

namespace somi
{

namespace props
{
OFCondition from_json(const Json::Value& value_, <%= $entry_class_name %>& e, EntryReadMode mode);
OFCondition from_json(const Json::Value& value_, <%= $entry_class_name %>& e, <%= $entry_class_name %>::ChangeMask& change_mask, EntryReadMode mode);

Json::Value to_json(const <%= $entry_class_name %>& e, bool storage_operation);
Json::Value to_json(const <%= $entry_class_name %>& e, const <%= $entry_class_name %>::ChangeMask& fields_mask, bool storage_operation);
}
}
#endif // <%= $header_define_id %>