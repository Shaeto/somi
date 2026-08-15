#include <somi/error.h>
#include <somi/auth/error.h>

makeOFConditionConst(EC_AuthIllegalParameter, OFM_somiauth, EAuth_IllegalParameter, OF_error, "Illegal parameter");
makeOFConditionConst(EC_AuthMissingParameter, OFM_somiauth, EAuth_MissingParameter, OF_error, "Missing parameter");
makeOFConditionConst(EC_AuthInternalError, OFM_somiauth, EAuth_InternalError, OF_error, "Internal error");
makeOFConditionConst(EC_AuthorizationInvalid,
    OFM_somiauth,
    EAuth_AuthorizationInvalid,
    OF_error,
    "The provided authorization grant or refresh token is invalid, expired or revoked");
makeOFConditionConst(EC_AuthorizationInappropriate,
    OFM_somiauth,
    EAuth_AuthorizationInappropriate,
    OF_error,
    "The provided authorization or refresh token was issued by another system");
makeOFConditionConst(EC_AuthTokenNotFound, OFM_somiauth, EAuth_TokenNotFound, OF_error, "Authorization token not found");
