/* Canonical UCN identifier keys. Ordinary ASCII names are unchanged.
** $$U followed by ASCII and $hhhh (four lowercase hex digits) is the
** reversible external encoding. $$J denotes a module-local intern key
** for an extended internal name, never an external assembler name. */
#ifndef CCUCNID_H
#define CCUCNID_H
#define UCN_EXTERNAL(s) ((s)[0]=='$' && (s)[1]=='$' && (s)[2]=='U')
#define UCN_INTERNAL(s) ((s)[0]=='$' && (s)[1]=='$' && (s)[2]=='J')
#define UCN_NAME(s) (UCN_EXTERNAL(s) || UCN_INTERNAL(s))
#define UCN_MAPPED_INTERNAL(s) (UCN_INTERNAL(s) || strlen(s)==IDENTSIZE-1)
extern int ucn_ident_allowed(unsigned INT, int);
extern char *ucn_key(char *);
extern char *ucn_fullname(char *);
#endif
