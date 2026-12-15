#ifndef KCC_CCVLA_H
#define KCC_CCVLA_H

struct type;
struct node;
struct symbol;

/* The parser normalizes bounds to inttype (one address word). */
int vla_array(struct type *);
struct node *vla_bound(struct type *, int);
struct node *vla_bytes(struct type *, int);

/* Shared VLA metadata kept outside TYPE/SYMBOL to avoid structure growth. */
int vlainfoexists(struct type *);
int vlainfoadd(struct type *, struct node *, struct symbol *, int);
void vlaboundsetsym(struct type *, struct symbol *);
struct node *vlaboundexpr(struct type *);
int vlaboundcaptured(struct type *);
void vlaboundsetcaptured(struct type *);
struct symbol *vlaboundsym(struct type *);

int vlaobjaddmeta(struct symbol *, struct symbol *, struct symbol *);
struct symbol *vlabase(struct symbol *);
void vlaobjmark(struct symbol *, struct symbol *);
struct symbol *vlaobjmarkget(struct symbol *);

void vlaclear(void);

#endif
