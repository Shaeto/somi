% my ($schemas, $args) = @_;
% use genutils;
% use POSIX qw(strftime);
<%
  # инициализируем инструменты
  my $gt = genutils->new();

  my ($scalars_schema, %table_schemas);

  foreach my $schema (@$schemas) {
    my $id = $schema->{"\$id"};
    $id =~ s/^.*\/([^\/]+)$/$1/g;

    if ( $id =~ /Table$/ ) {
        $table_schemas{$id} = $schema;
    } elsif ( $id =~ /scalars$/ ) {
        $scalars_schema = $schema;
    }
  }

  # берем список скаляров если предоставлены
  my $scalars = $scalars_schema->{ properties };

  # сортировать скаляры будем по имени
  my @scalar_names = sort { $a cmp $b } keys %$scalars;

  # и таблицы также по имени
  my @table_names = sort { $a cmp $b } keys %table_schemas;
%>/* Этот включаемый файл был сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые внесённые сюда изменения будут потеряны */

% foreach my $t (@table_names) {
%  my $entry_id = ucfirst ($t =~ s/Table$/Entry/gr);
%  my $entry_header_name = lc $entry_id;
#include <somi/properties/json_<%= $entry_header_name %>.h>
% }
#include <somi/properties/json_scalars.h>
#include <somi/properties/urn.h>
#include <somi/properties/names.h>

namespace somi
{
namespace props
{

subscriptions Manager::subscribe_all(
    const std::string& listener_id_prefix, const std::string& topic_prefix,
    const somi::props::subscription::handler_t& handler)
{
    subscriptions subs;

% foreach my $t (@table_names) {
%   my $class_name = ucfirst $t;
%   my $prop_name = lcfirst $t;
    subs.push_back(std::make_unique<somi::props::table_subscription<somi::props::TableEntity<somi::props::<%= $class_name %>>>>(
        listener_id_prefix + std::string{ somi::props::name::<%= $prop_name %> },
        topic_prefix + std::string{ somi::props::name::<%= $prop_name %> },
        std::string{ somi::props::urn::<%= $prop_name %> },
        persistence_.get_<%= $prop_name %>(),
        handler));
% }

% foreach my $s (@scalar_names) {
%   my $class_name = ucfirst($s) . "Scalar";
%   my $prop_name = lcfirst $s;
    subs.push_back(std::make_unique<somi::props::scalar_subscription<somi::props::ScalarEntity<somi::props::<%= $class_name %>>>>(
        listener_id_prefix + std::string{ somi::props::name::<%= $prop_name %> },
        topic_prefix + std::string{ somi::props::name::<%= $prop_name %> },
        std::string{ somi::props::urn::<%= $prop_name %> },
        persistence_.get_<%= $prop_name %>(),
        handler));
% }

    return subs;
}

} // namespace props
} // namespace somi
