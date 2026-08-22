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
%>#ifndef NSSOMI_PROPERTIES_URN_H
#define NSSOMI_PROPERTIES_URN_H

/* Этот заголовочный файл был сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые внесённые сюда изменения будут потеряны */

#include <string_view>

namespace somi
{
namespace props
{
namespace urn
{
% foreach my $t (@table_names) {
inline constexpr std::string_view <%= $t %> = "urn:somi:prop:table:<%= $t %>";
% }

% foreach my $s (@scalar_names) {
inline constexpr std::string_view <%= $s %> = "urn:somi:prop:scalar:<%= $s %>";
% }
} // namespace name
} // namespace props
} // namespace somi
#endif // NSSOMI_PROPERTIES_URN_H
