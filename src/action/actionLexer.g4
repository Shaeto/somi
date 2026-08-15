lexer grammar actionLexer;

/*
 * Lexer Rules
 *
 * FYI: Lexer rule names must begin with an uppercase letter, which distinguishes them from parser rule names
 */

COMMA: ',' ;

ASSIGN: '=' ;
CONCAT: '+' ;

LRBRACE: '(' ;
RRBRACE: ')' ;

LSBRACE: '[' ;
RSBRACE: ']' ;

OPDEF: 'DEF' ;
OPCREATE: ('C' | 'CREATE') ;
OPSET: ('S' | 'SET') ;
OPREMOVE: ('R' | 'REMOVE') ;
OPMODIFY: ('M' | 'MODIFY') ;
OPINSERT: ('I' | 'INSERT') ;

STRING : '"' ( ESC | ~["\\\r\n] )* '"' ;
fragment ESC
    : '\\' .
    | '\\' DIG DIG DIG
    | '\\u' HEX HEX HEX HEX
    ;
fragment DIG: [0-9] ;
fragment HEX: [0-9a-fA-F] ;

HEX_NUMBER
    : '0' [xX] [0-9a-fA-F]+
    ;

DEC_NUMBER
    : '0' | [1-9] [0-9]*
    ;

OCT_NUMBER : '0' [0-7]+ ;

VR: 'VR' ;

CONTEXT: 'CONTEXT' ;
DICOM: 'DICOM' ;
HL7: 'HL7' ;
ORDER: 'ORDER' ;
KEYVALUE: 'KEYVALUE' ;
SEQUENCE: 'SEQUENCE' ;

WHITESPACE: [ \r\n\t]+ -> skip;

COMMENT
    : '#' ~[\r\n]* '\r'? '\n' -> skip
    ;

FUNC_DATE: 'DICOM_DATE' ;
FUNC_TIME: 'DICOM_TIME' ;
FUNC_DATETIME: 'DICOM_DATETIME' ;
FUNC_UPCASE: 'UC' ;
FUNC_LOCASE: 'LC' ;
FUNC_DICOM_NEWUID: 'DICOM_NEWUID' ;
FUNC_NEWUUID: 'NEW_UUID' ;
FUNC_PADL: 'PAD_LEFT' ;
FUNC_PADR: 'PAD_RIGHT' ;

SCRIPT_START: '${' -> pushMode(SCRIPT_MODE_1);

REGEXSR: '=~' [ ]* -> pushMode(REGEX_SR_MODE) ;

mode REGEX_SR_MODE;

REGEXOPCODE: 's' ;

REGEXPAT
    : '/' (~[\r\n/] | '\\/')* -> pushMode(REGEX_SR1_MODE)
    ;

mode REGEX_SR1_MODE;

REGEXREPL
    : '/' (~[\r\n/] | '\\/')* -> pushMode(REGEX_SR2_MODE)
    ;

mode REGEX_SR2_MODE;

REGEXOPT
    : '/' [a-z]* -> popMode, popMode, popMode
    ;

// двухрежимный лексер скрипта сделан для чистого получения SCRIPT_BODY без закрывающего символа }
// внимание - в пользовательском коде парсера нужно заменять в SCRIPT_BODY \{ и \} на { и } !
mode SCRIPT_MODE_1;

SCRIPT_LCURLY: '{' -> type(SCRIPT_BODY), pushMode(SCRIPT_MODE_2);
SCRIPT_ESCAPED: '\\' . -> type(SCRIPT_BODY);
SCRIPT_END: '}' -> popMode;
SCRIPT_BODY: ~[\\{}]+ ;

mode SCRIPT_MODE_2;

SCRIPT_LCURLY_2: '{' -> type(SCRIPT_BODY), pushMode(SCRIPT_MODE_2);
SCRIPT_ESCAPED_2: '\\' . -> type(SCRIPT_BODY);
SCRIPT_RCURLY: '}' -> type(SCRIPT_BODY), popMode;
SCRIPT_BODY_2: ~[\\{}]+ -> type(SCRIPT_BODY);
