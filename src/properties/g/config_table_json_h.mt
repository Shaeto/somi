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

  my $table_class_name = ucfirst $table_id;
  my $table_header_name = lc $table_id;

  my $header_define_id = 'NSSOMI_PROPERTIES_' . uc($table_id) . '_JSON_H';
%>#ifndef <%= $header_define_id %>
#define <%= $header_define_id %>

/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include <dcmtk/ofstd/ofcond.h>

#include <json/value.h>

#include <somi/properties/<%= $table_header_name %>.h>

namespace somi
{

namespace props
{

OFCondition from_json(const Json::Value& value, <%= $table_class_name %>& t, bool storage_operation);
Json::Value to_json(const <%= $table_class_name %>& t, bool storage_operation);
OFCondition entry_to_json(Json::Value& entry, const <%= $table_class_name %>& t, const <%= $table_class_name %>::index_type index);
OFCondition entry_to_json(Json::Value& entry, const <%= $entry_class_name %>& e, const EntryMeta& m, const <%= $table_class_name %>::index_type index);
OFCondition entry_to_json(Json::Value& entry, const <%= $entry_class_name %>& e, const <%= $entry_class_name %>::ChangeMask& change_mask, const EntryMeta& m, const <%= $table_class_name %>::index_type index);

}
}
#endif // <%= $header_define_id %>