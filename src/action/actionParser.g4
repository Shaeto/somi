parser grammar actionParser;

options { tokenVocab=actionLexer; }

/*
 * Parser Rules
 */

somiactions
    : somiaction* EOF
    ;

somiaction
    : OPDEF doctype docname                        #DefDocAction
    | OPCREATE field ASSIGN expression             #CreateAction
    | OPSET field ASSIGN expression                #SetAction
    | OPMODIFY field ASSIGN expression             #ModifyAction
    | OPINSERT field ASSIGN expression             #InsertAction
    | OPREMOVE field                               #RemoveAction
    | OPCREATE object ASSIGN contextdoc            #CreateObjectAction
    | OPMODIFY object ASSIGN contextdoc            #ModifyObjectAction
    | OPREMOVE object                              #RemoveObjectAction
    | OPCREATE contextdoc ASSIGN expression        #CreateExprContextDocAction
    | OPSET contextdoc ASSIGN expression           #SetExprContextDocAction
    | OPCREATE contextdoc ASSIGN contextdoc        #CreateContextDocAction
    | OPSET contextdoc ASSIGN contextdoc           #SetContextDocAction
    | OPREMOVE contextdoc                          #RemoveContextDocAction
    | script                                       #ScriptAction
    | COMMENT                                      #CommentAction
    ;

field
    : dicomfield
    | hl7field
    | kvdest
    ;

object
    : order
    ;

expression
    : expression REGEXSR regexreplace             #ExpressionRegularExpression
    | expression CONCAT expression                #ExpressionConcatenation
    | LRBRACE expression RRBRACE                  #ExpressionParentheses
    | dicomfield                                  #ExpressionDicomField
    | hl7field                                    #ExpressionHL7Field
    | kvsource                                    #ExpressionKeyValue
    | seqsource                                   #ExpressionAutoSequence
    | func                                        #ExpressionFunction
    | script                                      #ExpressionScript
    | STRING                                      #ExpressionString
    | DEC_NUMBER                                  #ExpressionDecimalNumber
    | HEX_NUMBER                                  #ExpressionHexNumber
    | OCT_NUMBER                                  #ExpressionOctalNumber
    ;

contextdoc
    : CONTEXT LSBRACE docname RSBRACE
    ;

regexreplace
    : regexpreplaceOpcode regexPattern regexReplacement regexpreplaceOptions
    ;

regexpreplaceOpcode
    : REGEXOPCODE
    ;

regexPattern
    : REGEXPAT
    ;

regexReplacement
    : REGEXREPL
    ;

regexpreplaceOptions
    : REGEXOPT
    ;

script: SCRIPT_START SCRIPT_BODY* SCRIPT_END ;

dicomfield
    : DICOM LSBRACE dicompath (COMMA dicomfieldoption)* RSBRACE
    | DICOM LSBRACE docname COMMA dicompath (COMMA dicomfieldoption)* RSBRACE
    ;

hl7field
    : HL7 LSBRACE hl7path (COMMA hl7fieldoption)* RSBRACE
    | HL7 LSBRACE docname COMMA hl7path (COMMA hl7fieldoption)* RSBRACE
    ;

kvsource
    : KEYVALUE LSBRACE kvpath (COMMA kvdefvalue (COMMA kvlifetime)? )? RSBRACE
    ;

seqsource
    : SEQUENCE LSBRACE seqpath RSBRACE
    ;

order
    : ORDER LSBRACE orderpath RSBRACE
    ;

kvdest
    : KEYVALUE LSBRACE kvpath COMMA kvlifetime RSBRACE
    ;

doctype
    : DICOM
    | HL7
    ;

docname
    : STRING
    ;

orderpath
    : storagename COMMA dicomuid
    ;

storagename
    : expression
    ;

dicomuid
    : expression
    ;

dicompath
    : expression
    ;

dicomfieldoption
    : VR ASSIGN STRING
    | OPDEF ASSIGN expression
    ;

hl7path
    : expression
    ;

hl7fieldoption
    : OPDEF ASSIGN expression
    ;

kvpath
    : expression
    ;

kvdefvalue
    : expression
    ;

kvlifetime
    : DEC_NUMBER
    ;

seqpath
    : expression
    ;

func
    : funcname LRBRACE parameterList? RRBRACE
    ;

funcname
    : FUNC_DATE
    | FUNC_TIME
    | FUNC_DATETIME
    | FUNC_UPCASE
    | FUNC_LOCASE
    | FUNC_DICOM_NEWUID
    | FUNC_NEWUUID
    | FUNC_PADL
    | FUNC_PADR
    ;

parameterList
    : parameterDeclaration (COMMA parameterDeclaration)*
    ;

parameterDeclaration
    : expression
    ;
