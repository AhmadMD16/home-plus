#include <math.h>
#include <time.h>
static inline double prayer_angle(time_t now)
{
    double d=now/86400.-10957.5, rad=M_PI/180;
    double D=(297.8502+12.19074912*d)*rad, M=(357.5291+.98560028*d)*rad;
    double L=(134.9634+13.064993*d)*rad;
    double p=D+rad*(6.289*sin(L)+1.274*sin(2*D-L)+.658*sin(2*D)+.214*sin(2*L)-1.915*sin(M));
    return p;
}
