unsigned crc(const unsigned char *p, int n){unsigned c=~0u;for(int i=0;i<n;i++){c^=p[i];for(int k=0;k<8;k++)c=(c>>1)^(0xEDB88320u&-(c&1));}return ~c;}
unsigned hash(const char *s){unsigned h=2166136261u;while(*s){h^=(unsigned char)*s++;h*=16777619u;}return h;}
void sort(int *a,int n){for(int i=1;i<n;i++){int v=a[i],j=i-1;while(j>=0&&a[j]>v){a[j+1]=a[j];j--;}a[j+1]=v;}}
int collatz(unsigned n){int s=0;while(n!=1){n=n&1?3*n+1:n>>1;s++;}return s;}
int sieve(unsigned char *f,int n){int c=0;for(int i=2;i<n;i++)f[i]=1;for(int i=2;i<n;i++)if(f[i]){c++;for(int j=i+i;j<n;j+=i)f[j]=0;}return c;}
unsigned popc(unsigned x){x=x-((x>>1)&0x55555555u);x=(x&0x33333333u)+((x>>2)&0x33333333u);x=(x+(x>>4))&0x0f0f0f0fu;return (x*0x01010101u)>>24;}
unsigned rev(unsigned x){x=((x>>1)&0x55555555u)|((x&0x55555555u)<<1);x=((x>>2)&0x33333333u)|((x&0x33333333u)<<2);x=((x>>4)&0x0f0f0f0fu)|((x&0x0f0f0f0fu)<<4);return (x<<24)|((x&0xff00u)<<8)|((x>>8)&0xff00u)|(x>>24);}
int find(const short *a,int n,short v){int l=0,h=n;while(l<h){int m=(l+h)/2;if(a[m]<v)l=m+1;else h=m;}return l;}
unsigned field(unsigned a,unsigned b,unsigned c){return ((a&0xffu)<<16)|((b>>3)&0x1f00u)|((c&7u)<<2)|(unsigned char)(a+b);}
int clampsum(const signed char *a,int n){int s=0;for(int i=0;i<n;i++){int v=a[i]*3;if(v>127)v=127;if(v<-128)v=-128;s+=(signed char)v;}return s;}
unsigned mix(unsigned a,unsigned b,unsigned c){a-=c;a^=(c<<4)|(c>>28);c+=b;b-=a;b^=(a<<6)|(a>>26);a+=c;c-=b;c^=(b<<8)|(b>>24);b+=a;return a^b^c;}
void copyw(unsigned short *d,const unsigned char *s,int n){for(int i=0;i<n;i++)d[i]=(unsigned short)(s[2*i]|(s[2*i+1]<<8));}
