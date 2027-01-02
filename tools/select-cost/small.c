unsigned char add8(unsigned char a,unsigned char b){return a+b;}
unsigned char mask8(unsigned char a,unsigned char b){return (unsigned char)((a&0xf)|(b<<4));}
unsigned short join(unsigned char a,unsigned char b){return (unsigned short)(a<<8|b);}
unsigned char hi(unsigned short a){return a>>8;}
unsigned short add16(unsigned short a,unsigned short b){return a+b;}
short ext(signed char a){return a;}
unsigned char loop8(unsigned char n){unsigned char s=0;while(n){s+=n&3;n>>=1;}return s;}
unsigned short loop16(unsigned short n){unsigned short s=1;while(n){s^=n;n>>=1;}return s;}
int lt(short a,short b){return a<b;}
unsigned char pick(unsigned char a,unsigned char b){return a<b?a:b;}
