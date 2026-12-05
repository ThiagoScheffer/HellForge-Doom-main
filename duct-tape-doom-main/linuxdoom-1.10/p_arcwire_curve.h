#ifndef P_ARCWIRE_CURVE_H
#define P_ARCWIRE_CURVE_H
/* World-unit curve. No renderer dependencies, stable for all quality modes. */
static inline double ArcWireOpening(double distance){
    double u=(distance-96.0)/320.0;
    if(u<=0)return 0;if(u>=1)return 1;return u*u*(3-2*u);
}
static inline int ArcWireDamage(double distance){return (int)(60.5-36.0*ArcWireOpening(distance));}
#endif
