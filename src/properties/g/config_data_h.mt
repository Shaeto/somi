% my ($schemas, $args) = @_;
% use POSIX qw(strftime);
<%
  my $tables = [];
  my ($scalars_schema, @table_schemas);

  foreach my $schema (sort { $a->{"\$id"} cmp $b->{"\$id"} } @$schemas) {
    my $id = $schema->{"\$id"};
    $id =~ s/^.*\/([^\/]+)$/$1/g;

    if ( $id =~ /Table$/ ) {
        push @table_schemas, $schema;
        push @$tables, $id;
    } else {
        $scalars_schema = $schema;
    }
  }

  # берем список скаляров если предоставлены
  my $scalars = $scalars_schema->{ properties };

  # сортировать скаляры будем по имени
  my @scalar_names = sort { $a cmp $b } keys %$scalars;

  # и таблицы также по имени
  my @table_names = sort { $a cmp $b } @$tables;
%>#ifndef NSSOMI_PROPERTIES_ENTITIES_H
#define NSSOMI_PROPERTIES_ENTITIES_H

/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

% foreach my $t (@table_names) {
#include <somi/properties/<%= lc $t %>.h>
% }
#include <somi/properties/scalars.h>
#include <somi/properties/entity.h>
#include <somi/properties/error.h>

#include <chrono>

namespace somi
{

namespace props
{

class Persistence {
public:
    Persistence(std::chrono::milliseconds update_event_freq)<%
  my $bc_ = 0;
  foreach my $schema (@table_schemas) {
    my $uniqueKeys = $schema->{ 'uniqueKeys' } // [];
    if (1) {
      my $id = $schema->{'$id'};
      $id =~ s/^.*\/([^\/]+)$/$1/g;
      my $t = ucfirst $id;
%><%= ($bc_ == 0 ? ':' : ',') %>
    <%= $id %>_(update_event_freq)<%
      $bc_ = 1;
    }
  }
  foreach my $s (@scalar_names) {
%><%= ($bc_ == 0 ? ':' : ',') %>
    <%= $s %>_(update_event_freq)<%
      $bc_ = 1;
  }
%> {
    }

    virtual ~Persistence() {}

% foreach my $t (@table_names) {
    TableEntity<<%= ucfirst $t %>>& get_<%= $t %>()
    {
        return <%= $t %>_;
    }
% }

% foreach my $s (@scalar_names) {
    ScalarEntity<<%= ucfirst $s %>Scalar>& get_<%= $s %>()
    {
        return <%= $s %>_;
    }
% }

    virtual void dispatchEvents()
    {
% foreach my $t (@table_names) {
        <%= $t %>_.dispatchEvents();
% }

% foreach my $s (@scalar_names) {
        <%= $s %>_.dispatchEvents();
% }
    }

protected:
private:
% foreach my $t (@table_names) {
    TableEntity<<%= ucfirst $t %>> <%= $t %>_;
% }

% foreach my $s (@scalar_names) {
    ScalarEntity<<%= ucfirst $s %>Scalar> <%= $s %>_;
% }
};

}
}
#endif // NSSOMI_PROPERTIES_ENTITIES_H