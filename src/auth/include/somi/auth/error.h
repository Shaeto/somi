#ifndef NSSOMI_AUTH_ERRORS_H
#define NSSOMI_AUTH_ERRORS_H

#include <dcmtk/ofstd/ofcond.h>

const unsigned short EAuth_IllegalParameter = 0x0100;
const unsigned short EAuth_MissingParameter = 0x0101;
const unsigned short EAuth_InternalError = 0x0102;
const unsigned short EAuth_AuthorizationInvalid = 0x0103;
const unsigned short EAuth_AuthorizationInappropriate = 0x0104;
const unsigned short EAuth_TokenNotFound = 0x0105;

extern const OFConditionConst EC_AuthIllegalParameter;
extern const OFConditionConst EC_AuthMissingParameter;
extern const OFConditionConst EC_AuthInternalError;
extern const OFConditionConst EC_AuthorizationInvalid;
extern const OFConditionConst EC_AuthorizationInappropriate;
extern const OFConditionConst EC_AuthTokenNotFound;

#endif  // NSSOMI_AUTH_ERRORS_H