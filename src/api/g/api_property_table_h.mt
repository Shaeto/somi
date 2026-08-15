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

  my $header_define_id = 'NSSOMI_API_' . uc($table_id) . '_H';
%>#ifndef <%= $header_define_id %>
#define <%= $header_define_id %>

/* Этот шаблон сгенерирован автоматически [<%= strftime "%d-%m-%Y %H:%M:%S", localtime %>]
   любые изменения внесенные в данный файл будут потеряны */

#include "somi/logfactory.h"
#include "somi/webapi/webapi.h"
#include "somi/properties/<%= $table_header_name %>.h"

namespace somi
{
namespace api
{

class <%= $table_class_name %>REST : public somi::web::HTTPRequestHandler, public SomiLogger
{
public:
    <%= $table_class_name %>REST(somi::props::<%= $table_class_name %>& <%= $table_id %>);

    ~<%= $table_class_name %>REST() override;

protected:

    bool waGet(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
    bool waPost(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
    bool waPut(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;
    bool waDelete(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::web::HTTPResponse& rsp) override;

    const somi::access::Scopes & scopes() const override
    {
        return scopes_;
    }

    void audit(std::string_view message) const override;
    bool reportError(somi::web::HTTPResponse& rsp, int status_code, const std::string& text, int err_code = 0, std::string detail = "") override;

    bool hasAccess(const somi::access::Credential& credential, const somi::web::HTTPRequest& req, somi::access::Permission permission) const override;
private:
    somi::access::Scopes scopes_;
    somi::props::<%= $table_class_name %> & <%= $table_id %>_;
};

}
}
#endif // <%= $header_define_id %>