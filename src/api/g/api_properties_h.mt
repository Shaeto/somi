% my ($schemas, $args) = @_;
% use POSIX qw(strftime);
<%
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
%>#ifndef NSSOMI_API_PROPERTIES_H
#define NSSOMI_API_PROPERTIES_H

/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include <memory>

#include "somi/logfactory.h"
#include "somi/webapi/webapi.h"
#include "somi/properties/entities.h"

namespace somi
{
namespace api
{

class Properties: public SomiLogger
{
public:
    Properties(somi::props::Persistence & persistence);
    ~Properties() override;

    void registerEndPoints(somi::web::HTTPServer& server);
protected:
private:
    somi::props::Persistence & persistence_;
};

}
}
#endif // NSSOMI_API_PROPERTIES_H