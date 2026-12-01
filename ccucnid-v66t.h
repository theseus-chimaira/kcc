/* Canonical UCN identifier keys. Ordinary ASCII names are unchanged.
** $$U followed by ASCII and $hhhh (four lowercase hex digits) is the
** reversible external encoding. $$J denotes a module-local intern key
** for an extended internal name, never an external assembler name. */
#ifndef CCUCNID_V66T_H
#define CCUCNID_V66T_H
#define UCN_EXTERNAL_V66T(s) ((s)[0]=='$' && (s)[1]=='$' && (s)[2]=='U')
#define UCN_INTERNAL_V66T(s) ((s)[0]=='$' && (s)[1]=='$' && (s)[2]=='J')
#define UCN_NAME_V66T(s) (UCN_EXTERNAL_V66T(s) || UCN_INTERNAL_V66T(s))
#define UCN_MAPPED_INTERNAL_V66T(s) (UCN_INTERNAL_V66T(s) || strlen(s)==IDENTSIZE-1)
extern int ucn_ident_allowed_v66t(unsigned INT, int);
extern char *ucn_key_v66t(char *);
extern char *ucn_fullname_v66t(char *);
#endif
