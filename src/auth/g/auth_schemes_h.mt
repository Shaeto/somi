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
%>#ifndef NSSOMI_AUTH_SCHEMES_H
#define NSSOMI_AUTH_SCHEMES_H

/* Этот заголовочный файл был сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые внесённые сюда изменения будут потеряны */

#include <string_view>
#include <array>

namespace somi
{
namespace access
{

namespace topic
{
% foreach my $t (@table_names) {
inline constexpr std::string_view <%= $t %> = "properties.<%= $t %>";
% }

% foreach my $s (@scalar_names) {
inline constexpr std::string_view <%= $s %> = "properties.<%= $s %>";
% }
}  // namespace topic

namespace scope
{
% foreach my $t (@table_names) {
% my $scope = $table_schemas{$t}->{scope} || 'somi';
inline constexpr std::string_view <%= $t %> = "<%= $scope %>";
% }

% foreach my $s (@scalar_names) {
% my $scope = $scalars->{$s}->{scope} || 'somi';
inline constexpr std::string_view <%= $s %> = "<%= $scope %>";
% }
}  // namespace scope

inline constexpr std::array<std::pair<std::string_view, std::string_view>, <%= scalar(@table_names) + scalar(@scalar_names) %>> topic_scope_array = {
{
% foreach my $t (@table_names) {
    {topic::<%= $t %>, scope::<%= $t %>},
% }

% foreach my $s (@scalar_names) {
    {topic::<%= $s %>, scope::<%= $s %>},
% }
}
};

}
}
#endif // NSSOMI_AUTH_SCHEMES_H