% my ($schemas, $args) = @_;
% use genutils;
% use POSIX qw(strftime);
<%
  # инициализируем инструменты
  my $gt = genutils->new();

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
%>#ifndef NSSOMI_PROPERTIES_JSON_STORAGE_H
#define NSSOMI_PROPERTIES_JSON_STORAGE_H

/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include <filesystem>
#include <somi/properties/entities.h>

namespace somi
{

namespace props
{

class JsonStorage
{
public:
    JsonStorage(Persistence & properties, std::filesystem::path base_path);
    bool read();
    bool open(bool readOnly);
    void close();
protected:
    const std::filesystem::path base_path_;

% foreach my $t (@table_names) {
    OFCondition read<%= ucfirst $t %>();
    OFCondition write<%= ucfirst $t %>();
% }

% foreach my $s (@scalar_names) {
%   next if $scalars->{ $s }->{ hide };
%   next if $scalars->{ $s }->{ memOnly };
%   my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions($scalars->{ $s });
    OFCondition read<%= ucfirst $s %>Scalar();
%   next unless $writeAllowed;
    OFCondition write<%= ucfirst $s %>Scalar();
% }
private:
    Persistence & properties_;
};

}
}
#endif // NSSOMI_PROPERTIES_JSON_STORAGE_H