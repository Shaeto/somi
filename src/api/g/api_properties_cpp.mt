% my ($schemas, $args) = @_;
% use genutils;
% use POSIX qw(strftime);
<%
  # инициализируем инструменты
  my $gt = genutils->new;

  my $tables = [];
  my ($scalars_schema, @table_schemas);

  foreach my $schema (@$schemas) {
    my $id = $schema->{"\$id"};
    $id =~ s/^.*\/([^\/]+)$/$1/g;

    if ( $id =~ /Table$/ ) {
        push @table_schemas, $schema;
        push @$tables, $id;
    } elsif ( $id =~ /scalars$/ ) {
        $scalars_schema = $schema;
    }
  }

  # берем список скаляров если предоставлены
  my $scalars = $scalars_schema->{ properties };

  # сортировать скаляры будем по имени
  my @scalar_names = sort { $a cmp $b } keys %$scalars;

  # и таблицы также по имени
  my @table_names = sort { $a cmp $b } @$tables;
%>/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include "somi/api/consts.h"
#include "somi/api/properties.h"
#include "somi/api/scalars.h"

% foreach my $t (@table_names) {
#include "somi/api/<%= lc $t %>.h"
% }

namespace somi
{
namespace api
{

Properties::Properties(somi::props::Persistence & persistence) : persistence_(persistence)
{
}

void Properties::registerEndPoints(somi::web::HTTPServer& server)
{
% foreach my $t (@table_names) {
  {
    std::unique_ptr<<%= ucfirst $t %>REST> handler = std::make_unique<<%= ucfirst $t %>REST>(persistence_.get_<%= $t %>());
    chainLog(*handler);

    server.addHandler(somi::web::RoutePath("/api/properties/<%= $t %>",
      { HTTPRequestMethod::kGET, HTTPRequestMethod::kPOST, HTTPRequestMethod::kDELETE }, {}, PropHandlerTableLevel),
      std::move(handler));
  }

  {
    std::unique_ptr<<%= ucfirst $t %>REST> handler = std::make_unique<<%= ucfirst $t %>REST>(persistence_.get_<%= $t %>());
    chainLog(*handler);

    server.addHandler(somi::web::RoutePath("/api/properties/<%= $t %>/:id",
      { HTTPRequestMethod::kGET, HTTPRequestMethod::kPUT, HTTPRequestMethod::kDELETE }, { { "id", "\\d{1,16}" } }, PropHandlerEntryLevel),
      std::move(handler));
  }

  {
    std::unique_ptr<<%= ucfirst $t %>REST> handler = std::make_unique<<%= ucfirst $t %>REST>(persistence_.get_<%= $t %>());
    chainLog(*handler);

    server.addHandler(somi::web::RoutePath("/api/properties/<%= $t %>:batch",
      { HTTPRequestMethod::kGET, HTTPRequestMethod::kDELETE }, {}, PropHandlerBatchLevel),
      std::move(handler));
  }
% }
% foreach my $sn (@scalar_names) {
%   my $scalar = $scalars->{$sn};
%   next if $scalar->{ hide };
%   my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $scalar );
%   my @scalar_methods;
%   push(@scalar_methods, 'HTTPRequestMethod::kGET') if $readAllowed;
%   push(@scalar_methods, 'HTTPRequestMethod::kPUT') if $writeAllowed;
%   my $scalar_class_name = ucfirst($sn) . 'Scalar';
  {
    std::unique_ptr<<%= $scalar_class_name %>REST> handler = std::make_unique<<%= $scalar_class_name %>REST>(persistence_.get_<%= $sn %>());
    chainLog(*handler);

    server.addHandler(somi::web::RoutePath("/api/properties/<%= $sn %>", { <%= join(', ', @scalar_methods) %> }, {}), std::move(handler));
  }
% }
}

Properties::~Properties()
{
}

}
}