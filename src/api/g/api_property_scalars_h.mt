% my ($schemas, $args) = @_;
% use genutils;
% use POSIX qw(strftime);
<%
  # инициализируем инструменты
  my $gt = genutils->new;

  # в данном шаблоне нас интересует только одна схема
  my $scalars_schema = $schemas->[0];

  # берем список скаляров
  my $scalars = $scalars_schema->{ properties };

  # сортировать скаляры будем по имени
  my @scalar_names = sort { $a cmp $b } keys %$scalars;

%>#ifndef NSSOMI_API_SCALARS_H
#define NSSOMI_API_SCALARS_H

/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include "somi/logfactory.h"
#include "somi/webapi/webapi.h"
#include "somi/properties/scalars.h"

namespace somi
{
namespace api
{
<% foreach my $sn (@scalar_names) {
   next if $scalars->{ $sn }->{ hide };
   my ( $readAllowed, $writeAllowed, $createAllowed ) = $gt->getPropertyPermissions( $scalars->{ $sn } );
   my $scalar_class_name = ucfirst($sn) . 'Scalar';
   my $storage_class_name = ucfirst($sn) . 'Prop';
%>

class <%= $scalar_class_name %>REST : public somi::web::HTTPRequestHandler, public SomiLogger
{
public:
    <%= $scalar_class_name %>REST(somi::props::<%= $scalar_class_name %> & <%= $sn %>);

    ~<%= $scalar_class_name %>REST() override;

protected:

% if ($readAllowed) {
    bool waGet(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
% }
% if ($writeAllowed) {
    bool waPut(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
% }
    const somi::access::Scopes & scopes() const override
    {
        return scopes_;
    }

    void audit(std::string_view message) const override;
    bool reportError(somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code = 0, std::string detail = "") override;
private:
    somi::access::Scopes scopes_;
    somi::props::<%= $scalar_class_name %> & <%= $sn %>_;
};
% }

}
}
#endif // NSSOMI_API_SCALARS_H