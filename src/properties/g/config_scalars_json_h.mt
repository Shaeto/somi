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

%>#ifndef NSSOMI_PROPERTIES_SCALARS_JSON_H
#define NSSOMI_PROPERTIES_SCALARS_JSON_H

/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include <dcmtk/ofstd/ofcond.h>
#include <json/value.h>

#include <somi/properties/scalars.h>

namespace somi
{

namespace props
{
<%
  foreach my $pn (@properties) {
  next if $props->{ $pn }->{ hide };

  my ($form, $type, $subtype, $class) = $gt->get_property_type($props->{ $pn });
  my $cpp_type = $gt->get_property_cpp_type($pn, $form, $type, $subtype, $class);

  my $ext_class = $cpp_type eq $class;

  my $scalar_class_name = ucfirst($pn) . 'Scalar';
  my $storage_class_name = $ext_class ? $cpp_type : ucfirst($pn) . 'Prop';

  my $property_name = ucfirst($pn) . 'Prop';
%>
Json::Value to_json(const <%= $property_name %>& s);
OFCondition from_json(const Json::Value& value_, <%= $property_name %>& result, bool storage_operation);
% }
<%
 foreach my $pn (@properties) {
   next if $props->{ $pn }->{ hide };
   my $scalar_class_name = ucfirst($pn) . 'Scalar';
   my $storage_class_name = ucfirst($pn) . 'Prop';
   my $property_name = ucfirst($pn) . 'Prop';
%>
Json::Value to_json(const <%= $scalar_class_name %>& scalar);
Json::Value to_json(const <%= $property_name %>& s, const ScalarMeta& m);
OFCondition from_json(const Json::Value& node, <%= $scalar_class_name %>& scalar, bool storage_operation);
% }
}
}
#endif // NSSOMI_PROPERTIES_SCALARS_JSON_H