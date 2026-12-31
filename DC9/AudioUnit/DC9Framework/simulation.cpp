#include <stdio.h>
#include <math.h>
#include "JukeboxTypes.h"
#include "sinh.h"
#include "circular.h"
#include "simulation.h"

#define my_fabs(x) ((x) > 0 ? (x) : -(x))

/*
inline double sinh_lookup(double x) {
	if (x < 0) {
		x = -x;
		double findex = x/SINH_STEP_SIZE;
		#if BLAM_DEBUG
		if (x > SINH_MAX - SINH_STEP_SIZE) {
			WriteDebug("Large sinh input: %f\n", -x);
			x = SINH_MAX - SINH_STEP_SIZE;
		}
		#endif
		int rounded = (int)(findex + 0.5);
		if (rounded > 0) {
			double delta = findex - rounded + 1.0;
			double val_0 = *(double*)(sinh_table+rounded-1);
			double val_1 = *(double*)(sinh_table+rounded);
			double val_2 = *(double*)(sinh_table+rounded+1);
			double delta_1 = delta - 1.0;
			double delta_2 = delta - 2.0;
			double val_r = 0.5*delta_1*delta_2*val_0 - delta*delta_2*val_1 + 0.5*delta*delta_1*val_2;
			return -val_r;
		}
		else {
			int floored = (int)findex;
			double frac = findex - floored; 
			double val_1 = *(double*)(sinh_table+floored);
			double val_2 = *(double*)(sinh_table+floored+1);
			return -((1 - frac)*val_1 + frac*val_2);
		}
	}
	else {
		double findex = x/SINH_STEP_SIZE;
		#if BLAM_DEBUG
		if (x > SINH_MAX - SINH_STEP_SIZE) {
			WriteDebug("Large sinh input: %f\n", x);
			x = SINH_MAX - SINH_STEP_SIZE;
		}
		#endif
		int rounded = (int)(findex + 0.5);
		if (rounded > 0) {
			double delta = findex - rounded + 1.0;
			double val_0 = *(double*)(sinh_table+rounded-1);
			double val_1 = *(double*)(sinh_table+rounded);
			double val_2 = *(double*)(sinh_table+rounded+1);
			double delta_1 = delta - 1.0;
			double delta_2 = delta - 2.0;
			double val_r = 0.5*delta_1*delta_2*val_0 - delta*delta_2*val_1 + 0.5*delta*delta_1*val_2;
			return val_r;
		}
		else {
			int floored = (int)findex;
			double frac = findex - floored; 
			double val_1 = *(double*)(sinh_table+floored);
			double val_2 = *(double*)(sinh_table+floored+1);
			return (1 - frac)*val_1 + frac*val_2;
		}
	}
}
*/

inline double sinh_lookup(double x) {
	if (x < 0) {
		x = -x;
		double findex = x/SINH_STEP_SIZE;
		int floored = (int)findex;
		double frac = findex - floored; 
		double val_1 = *(double*)(sinh_table+floored);
		double val_2 = *(double*)(sinh_table+floored+1);
		return -((1 - frac)*val_1 + frac*val_2);
	}
	else {
		double findex = x/SINH_STEP_SIZE;
		int floored = (int)findex;
		double frac = findex - floored; 
		double val_1 = *(double*)(sinh_table+floored);
		double val_2 = *(double*)(sinh_table+floored+1);
		return (1 - frac)*val_1 + frac*val_2;
	}
}

gain_t::gain_t(double l) :
	level(l) {
}

inline double gain_t::tick(double input) {
	return level*input;
}

mixer_t::mixer_t(void) :
	mix(1.0) {
}

inline double mixer_t::tick(int system_sample_rate, double input1, double input2) {
	if (system_sample_rate) {
	}
	double mix_mix = mix;
	return (1 - mix_mix)*input1 + mix_mix*input2;
}

output_buffer_t::output_buffer_t(void) : 
	x_prev(0), x_prev_prev(0), y_prev(0), y_prev_prev(0) {
	double R1a = 510e3;
	double R1b = 92*10e3;
	double R1 = R1a*R1b/(R1a + R1b);
	double C1 = 0.1e-6;
	tao_1 = C1*R1;
	double C2 = 10e-6;
	double R2 = 100e3;
	tao_2 = C2*R2;
}

inline double output_buffer_t::tick(int system_sample_rate, double input) {
	double T = 1.0/system_sample_rate;
	double b2 = 4*tao_1*tao_2;
	double b1 = -8*tao_1*tao_2;
	double b0 = 4*tao_1*tao_2;
	double a2 = 4*tao_1*tao_2 - 2*T*tao_2 - 2*T*tao_1 + T*T;
	double a1 = 2*T*T - 8*tao_1*tao_2;
	double a0 = 2*T*tao_1 + 2*T*tao_2 + 4*tao_1*tao_2 + T*T;
	b2 /= a0;
	b1 /= a0;
	b0 /= a0;
	a2 /= a0;
	a1 /= a0;
	double x = input;
	double fir = b0*x + b1*x_prev + b2*x_prev_prev;
	double y = fir - a1*y_prev - a2*y_prev_prev;
	x_prev_prev = x_prev;
	x_prev = x;
	y_prev_prev = y_prev;
	y_prev = y;
	return y;
}

void output_buffer_t::reset(void) {
	x_prev = x_prev_prev = 0.0;
	y_prev = y_prev_prev = 0.0;
}

tone_filter_t::tone_filter_t(void) :
	x_prev(0), x_prev_prev(0), x_prev_prev_prev(0), y_prev(0), y_prev_prev(0), y_prev_prev_prev(0), tone(0.0), level(0.5), system_sample_rate_prev(0) {
}

inline double tone_filter_t::tick(int system_sample_rate, double input) {
	if (system_sample_rate != system_sample_rate_prev) {
		x_prev_prev_prev = x_prev_prev = x_prev = 0.0;
		y_prev_prev_prev = y_prev_prev = y_prev = 0.0;
		system_sample_rate_prev = system_sample_rate;
	}
	double b3, b2, b1, b0;
	b3 = b2 = b1 = b0 = 0.0;
	double a3, a2, a1, a0;
	a3 = a2 = a1 = a0 = 0.0;
	if (system_sample_rate == 1*48000) {
        // 1*48000
        b3 = -0.19542540681943030663*level + 3.1663991233486091351*tone - 3.1663991233486091351*level*tone + 3.3330517087880096159*level*tone*tone - 3.3330517087880096159*tone*tone + 0.19542540681943030663;
        b2 =  0.21120690165270686651*level - 3.1663991233486091351*tone + 3.1663991233486091351*level*tone - 3.3330517087880096159*level*tone*tone + 3.3330517087880096159*tone*tone - 0.21120690165270686651;
        b1 =  0.19542540681943030663*level - 3.1663991233486091351*tone + 3.1663991233486091351*level*tone - 3.3330517087880096159*level*tone*tone + 3.3330517087880096159*tone*tone - 0.19542540681943030663;
        b0 = -0.21120690165270686651*level + 3.1663991233486091351*tone - 3.1663991233486091351*level*tone + 3.3330517087880096159*level*tone*tone - 3.3330517087880096159*tone*tone + 0.21120690165270686651;
        a3 =  67.388021360450947333*tone*tone - 67.219719608801469451*tone - 0.58173219954722617848;
        a2 = -209.58324275709860544*tone*tone + 209.41490628616049435*tone + 2.1283152914545129104;
        a1 =  217.00394908154423005*tone*tone - 217.17225083319370793*tone - 2.5465758587221548135;
        a0 = -74.808727684896571942*tone*tone + 74.977064155834683032*tone + 1.0;

        // 1*44100
        //b3 = -0.20776848140030811495*level + 3.3784526998219897259*tone - 3.3784526998219897259*level*tone + 3.5562659998126207641*level*tone*tone - 3.5562659998126207641*tone*tone + 0.20776848140030811495;
		//b2 =  0.22609597057683161826*level - 3.3784526998219897259*tone + 3.3784526998219897259*level*tone - 3.5562659998126207641*level*tone*tone + 3.5562659998126207641*tone*tone - 0.22609597057683161826;
        //b1 =  0.20776848140030811495*level - 3.3784526998219897259*tone + 3.3784526998219897259*level*tone - 3.5562659998126207641*level*tone*tone + 3.5562659998126207641*tone*tone - 0.20776848140030811495;
		//b0 = -0.22609597057683161826*level + 3.3784526998219897259*tone - 3.3784526998219897259*level*tone + 3.5562659998126207641*level*tone*tone - 3.5562659998126207641*tone*tone + 0.22609597057683161826;
		//a3 =  65.737451529214400227*tone*tone - 65.557880256461957055*tone - 0.55372047143583377646;
		//a2 = -205.12825110867373208*tone*tone + 204.94863951544510055*tone + 2.0666216773411415005;
		//a1 =  213.04592173065655095*tone*tone - 213.22549300340899412*tone - 2.5128920629401856488;
		//a0 = -73.655122151197219097*tone*tone + 73.834733744425850622*tone + 1.0;
	}
	else if (system_sample_rate == 2*44100) {
        // 2*48000
		//b3 = -0.11215203368457559043*level + 1.7811943164418553051*tone - 1.7811943164418553051*level*tone + 1.8749413857282687422*level*tone*tone - 1.8749413857282687422*tone*tone + 0.11215203368457559043;
		//b2 =  0.11659081537427319612*level - 1.7811943164418553051*tone + 1.7811943164418553051*level*tone - 1.8749413857282687422*level*tone*tone + 1.8749413857282687422*tone*tone - 0.11659081537427319612;
		//b1 =  0.11215203368457559043*level - 1.7811943164418553051*tone + 1.7811943164418553051*level*tone - 1.8749413857282687422*level*tone*tone + 1.8749413857282687422*tone*tone - 0.11215203368457559043;
		//b0 = -0.11659081537427319612*level + 1.7811943164418553051*tone - 1.7811943164418553051*level*tone + 1.8749413857282687422*level*tone*tone - 1.8749413857282687422*tone*tone + 0.11659081537427319612;
		//a3 =  77.902422042417878386*tone*tone - 77.807742385098459482*tone - 0.76471260122320429197;
		//a2 = -237.88120595437148996*tone*tone + 237.78651653173235372*tone + 2.5195384810881245891;
		//a1 =  242.05557545555690749*tone*tone - 242.15025511287632639*tone - 2.7548248626441164081;
		//a0 = -82.076791543603295914*tone*tone + 82.171480966242432153*tone + 1.0;
        
        // 2*44100:
        b3 = -0.12054741602085940085*level + 1.9178858712817034576*tone - 1.9178858712817034576*level*tone + 2.0188272329281089027*level*tone*tone - 2.0188272329281089027*tone*tone + 0.12054741602085940085;
        b2 =  0.12574950639636988528*level - 1.9178858712817034576*tone + 1.9178858712817034576*level*tone - 2.0188272329281089027*level*tone*tone + 2.0188272329281089027*tone*tone - 0.12574950639636988528;
        b1 =  0.12054741602085940085*level - 1.9178858712817034576*tone + 1.9178858712817034576*level*tone - 2.0188272329281089027*level*tone*tone + 2.0188272329281089027*tone*tone - 0.12054741602085940085;
        b0 = -0.12574950639636988528*level + 1.9178858712817034576*tone - 1.9178858712817034576*level*tone + 2.0188272329281089027*level*tone*tone - 2.0188272329281089027*tone*tone + 0.12574950639636988528;
        a3 =  76.882881142920311358*tone*tone - 76.780936089956854920*tone - 0.74665623861556767943;
        a2 = -235.14285681780372632*tone*tone + 235.04090032024144376*tone + 2.481725652820048499;
        a1 =  239.63757376919486798*tone*tone - 239.73951882215832442*tone - 2.7350681166309177671;
        a0 = -81.377598094311453019*tone*tone + 81.479554591873735581*tone + 1.0;
	}
	else if (system_sample_rate == 4*44100) {
        // 4*48000
		//b3 = -0.060288941474787536861*level + 0.94812537955992000328*tone - 0.94812537955992000328*level*tone + 0.9980267153262315824*level*tone*tone - 0.9980267153262315824*tone*tone + 0.060288941474787536861;
		//b2 =  0.061470317795012716192*level - 0.94812537955992000328*tone + 0.94812537955992000328*level*tone - 0.9980267153262315824*level*tone*tone + 0.9980267153262315824*tone*tone - 0.061470317795012716192;
		//b1 =  0.060288941474787536861*level - 0.94812537955992000328*tone + 0.94812537955992000328*level*tone - 0.9980267153262315824*level*tone*tone + 0.9980267153262315824*tone*tone - 0.060288941474787536861;
		//b0 = -0.061470317795012716192*level + 0.94812537955992000328*tone - 0.94812537955992000328*level*tone + 0.9980267153262315824*level*tone*tone - 0.9980267153262315824*tone*tone + 0.061470317795012716192;
		//a3 =  84.045455129673440161*tone*tone - 83.995056080063417713*tone - 0.87475719444151589511;
		//a2 = -254.35825771079484468*tone*tone + 254.30785606215691774*tone + 2.7468829823971950214;
		//a1 =  256.58026438979716668*tone*tone - 256.63066343940718912*tone - 2.8721256525896424338;
		//a0 = -86.267461808675762156*tone*tone + 86.317863457313689099*tone + 1.0;
        
        // 4*44100:
        b3 = -0.065194792293663748047*level + 1.0261656655227186395*tone - 1.0261656655227186395*level*tone + 1.0801743847607564626*level*tone*tone - 1.0801743847607564626*tone*tone + 0.065194792293663748047;
        b2 =  0.066586482647148540396*level - 1.0261656655227186395*tone + 1.0261656655227186395*level*tone - 1.0801743847607564626*level*tone*tone + 1.0801743847607564626*tone*tone - 0.066586482647148540396;
        b1 =  0.065194792293663748047*level - 1.0261656655227186395*tone + 1.0261656655227186395*level*tone - 1.0801743847607564626*level*tone*tone + 1.0801743847607564626*tone*tone - 0.065194792293663748047;
        b0 = -0.066586482647148540396*level + 1.0261656655227186395*tone - 1.0261656655227186395*level*tone + 1.0801743847607564626*level*tone*tone - 1.0801743847607564626*tone*tone + 0.066586482647148540396;
        a3 =  83.474786751857665163*tone*tone - 83.420239476286635795*tone - 0.86444844099491273451;
        a2 = -252.82912579017812635*tone*tone + 252.77457545288831932*tone + 2.7257970274983506021;
        a1 =  255.23402604040947454*tone*tone - 255.28857331598050391*tone - 2.8613484129366137368;
        a0 = -85.879687002089013352*tone*tone + 85.934237339378820386*tone + 1.0;
	}
	else if (system_sample_rate == 8*48000) {
        // 8*48000
		b3 = -0.031287204442237266208*level + 0.48963509787222890242*tone - 0.48963509787222890242*level*tone + 0.5154053661812935815*level*tone*tone - 0.5154053661812935815*tone*tone + 0.031287204442237266208;
		b2 =  0.031592250231880550735*level - 0.48963509787222890242*tone + 0.48963509787222890242*level*tone - 0.5154053661812935815*level*tone*tone + 0.5154053661812935815*tone*tone - 0.031592250231880550735;
		b1 =  0.031287204442237266208*level - 0.48963509787222890242*tone + 0.48963509787222890242*level*tone - 0.5154053661812935815*level*tone*tone + 0.5154053661812935815*tone*tone - 0.031287204442237266208;
		b0 = -0.031592250231880550735*level + 0.48963509787222890242*tone - 0.48963509787222890242*level*tone + 0.5154053661812935815*level*tone*tone - 0.5154053661812935815*tone*tone + 0.031592250231880550735;
		a3 =  87.379977705166377941*tone*tone - 87.353950069724591222*tone - 0.93532157006661757136;
		a2 = -263.28740209433272838*tone*tone + 263.26137378779020445*tone + 2.869963670112707371;
		a1 =  264.43490060159876041*tone*tone - 264.46092823704054713*tone - 2.9346420825695081014;
		a0 = -88.527476212432409971*tone*tone + 88.553504518974933904*tone + 1.0;
        
        // 8*44100:
        //b3 = 0.53139972253336748476*tone - 0.033941284212286759998*level - 0.53139972253336748476*level*tone + 0.55936812898249208923*level*tone^2 - 0.55936812898249208923*tone^2 + 0.033941284212286759998
        //b2 = 0.034301627523577274887*level - 0.53139972253336748476*tone + 0.53139972253336748476*level*tone - 0.55936812898249208923*level*tone^2 + 0.55936812898249208923*tone^2 - 0.034301627523577274887
        //b1 = 0.033941284212286759998*level - 0.53139972253336748476*tone + 0.53139972253336748476*level*tone - 0.55936812898249208923*level*tone^2 + 0.55936812898249208923*tone^2 - 0.033941284212286759998
        //b0 = 0.53139972253336748476*tone - 0.034301627523577274887*level - 0.53139972253336748476*level*tone + 0.55936812898249208923*level*tone^2 - 0.55936812898249208923*tone^2 + 0.034301627523577274887
        //a3 = 87.077471851317139828*tone^2 - 87.049224157181166397*tone - 0.92980466412913850166
        //a2 = -262.47775787508550695*tone^2 + 262.44950938819424868*tone + 2.858806687451655885
        //a1 = 263.72313507745212734*tone^2 - 263.75138277158810077*tone - 2.929002000852129491
        //a0 = -88.322849053683760216*tone^2 + 88.351097540575018486*tone + 1.0
	}
	b3 /= a0;
	b2 /= a0;
	b1 /= a0;
	b0 /= a0;
	a3 /= a0;
	a2 /= a0;
	a1 /= a0;
	a0 /= a0;
	double x = input;
	double fir = b0*x + b1*x_prev + b2*x_prev_prev + b3*x_prev_prev_prev;
	double y = fir - a1*y_prev - a2*y_prev_prev - a3*y_prev_prev_prev;
	x_prev_prev_prev = x_prev_prev;
	x_prev_prev = x_prev;
	x_prev = x;
	y_prev_prev_prev = y_prev_prev;
	y_prev_prev = y_prev;
	y_prev = y;
    return y;
}

void tone_filter_t::reset(void) {
	x_prev = x_prev_prev = x_prev_prev_prev = 0.0;
	y_prev = y_prev_prev = y_prev_prev_prev = 0.0;
	system_sample_rate_prev = 0;
}

clipping_amp_ode_t::clipping_amp_ode_t(void) : 
	v(0), v_prev(0.0), v_prev_prev(0.0), drive(1.0), system_sample_rate_prev(0) {
	Vt = 45.3e-3;
	Is = 2.52e-9;
	C2 = 51e-12;
	R2 = 0.0;
	max = 0.0;
}

inline double clipping_amp_ode_t::tick(int system_sample_rate, double input) {
	if (system_sample_rate != system_sample_rate_prev) {
		v = 0.0;
		v_prev = 0.0;
		system_sample_rate_prev = system_sample_rate;
	}
	input = input + drive*input;
	R2 = 51e3 + drive*500e3;
	double delta = 1e-13;
    double v_help = v;
    while (1) {
        double v_over_Vt = v/Vt;
        double my_fabs_v_over_Vt = my_fabs(v_over_Vt);
        if (my_fabs_v_over_Vt > 700) {
            //printf("huge: %f\n", my_fabs_v_over_Vt);
            v = v_help;
            break;
        }
        else if (my_fabs_v_over_Vt > SINH_MAX) {
            //printf("large: %f\n", my_fabs_v_over_Vt);
            //double error1 = C2*(v - v_prev)*system_sample_rate - input + v/R2 + 2*Is*sinh(v/Vt);
            double error1 = C2*(1.5f*v - 2*v_prev + 0.5f*v_prev_prev)*system_sample_rate - input + v/R2 + 2*Is*sinh(v/Vt);
            if (my_fabs(error1) < 1e-9) {
                break;
            }
            v += delta;
            //double error2 = C2*(v - v_prev)*system_sample_rate - input + v/R2 + 2*Is*sinh(v/Vt);
            double error2 = C2*(1.5f*v - 2*v_prev + 0.5f*v_prev_prev)*system_sample_rate - input + v/R2 + 2*Is*sinh(v/Vt);
            double derivative = (error2 - error1)/delta;
            v = v - error2/derivative;
        }
        else {
            //double error1 = C2*(v - v_prev)*system_sample_rate - input + v/R2 + 2*Is*sinh_lookup(v/Vt);
            double error1 = C2*(1.5f*v - 2*v_prev + 0.5f*v_prev_prev)*system_sample_rate - input + v/R2 + 2*Is*sinh_lookup(v/Vt);
            if (my_fabs(error1) < 1e-9) {
                break;
            }
            v += delta;
            //double error2 = C2*(v - v_prev)*system_sample_rate - input + v/R2 + 2*Is*sinh_lookup(v/Vt);
            double error2 = C2*(1.5f*v - 2*v_prev + 0.5f*v_prev_prev)*system_sample_rate - input + v/R2 + 2*Is*sinh_lookup(v/Vt);
            double derivative = (error2 - error1)/delta;
            v = v - error2/derivative;
        }
	}
    double v_cur = v;
    v = 2*v_cur - v_prev; // linear estimate of next v
    //v = 3*v_cur - 3*v_prev + v_prev_prev; // quadratic estimate of next v
    v_prev_prev = v_prev;
    v_prev = v_cur;
	return v_cur;
}

void clipping_amp_ode_t::reset(void) {
	v = 0.0;
	v_prev = 0.0;
	v_prev_prev = 0.0;
	system_sample_rate_prev = 0;
}

clipping_amp_current_filter_t::clipping_amp_current_filter_t(void) : 
	x_prev(0), y_prev(0) {
	double C3 = 0.047e-6;
	double R3 = 4.7e3;
	tao_1 = 1/(C3*R3);
}

inline double clipping_amp_current_filter_t::tick(int system_sample_rate, double input) {
	double T = 1.0/system_sample_rate;
	double b1 = -1;
	double b0 = 1;
	double a1 = 2350*T*tao_1 - 4700;
	double a0 = 2350*T*tao_1 + 4700;
	b1 /= a0;
	b0 /= a0;
	a1 /= a0;
	double x = input;
	double fir = b0*x + b1*x_prev;
	double y = fir - a1*y_prev;
	x_prev = x;
	y_prev = y;
	return y;
}

void clipping_amp_current_filter_t::reset(void) {
	x_prev = 0.0;
	y_prev = 0.0;
}

clipping_amp_input_filter_t::clipping_amp_input_filter_t(void) : 
	x_prev(0), y_prev(0) {
	double C1 = 1e-6;
	double R1 = 10e3;
	tao_1 = C1*R1;
}

inline double clipping_amp_input_filter_t::tick(int system_sample_rate, double input) {
	double T = 1.0/system_sample_rate;
	double b1 = 2*tao_1;
	double b0 = -2*tao_1;
	double a1 = 2*tao_1 - T;
	double a0 = -T - 2*tao_1;
	b1 /= a0;
	b0 /= a0;
	a1 /= a0;
	double x = input;
	double fir = b0*x + b1*x_prev;
	double y = fir - a1*y_prev;
	x_prev = x;
	y_prev = y;
	return y;
}

void clipping_amp_input_filter_t::reset(void) {
	x_prev = 0.0;
	y_prev = 0.0;
}

input_buffer_t::input_buffer_t(void) : 
	x_prev(0), y_prev(0) {
	double R1a = 510e3;
	double R1b = 102*10e3;
	double R1 = 1e3 + R1a*R1b/(R1a + R1b);
	tao_1 = 0.02e-6*R1;
}

inline double input_buffer_t::tick(int system_sample_rate, double input) {
	double T = 1.0/system_sample_rate;
	double b1 = 2*tao_1;
	double b0 = -2*tao_1;
	double a1 = 2*tao_1 - T;
	double a0 = -T - 2*tao_1;
	b1 /= a0;
	b0 /= a0;
	a1 /= a0;
	double x = input;
	double fir = b0*x + b1*x_prev;
	double y = fir - a1*y_prev;
	x_prev = x;
	y_prev = y;
	return y;
}

void input_buffer_t::reset(void) {
	x_prev = 0.0;
	y_prev = 0.0;
}

simulation_t::simulation_t(void) {
	input_gain = new gain_t(1.5);
	input_buffer = new input_buffer_t;
	clipping_amp_input_filter = new clipping_amp_input_filter_t;
	clipping_amp_current_filter = new clipping_amp_current_filter_t;
	clipping_amp_ode = new clipping_amp_ode_t;
	tone_filter = new tone_filter_t;
	output_buffer = new output_buffer_t;
	output_gain = new gain_t(0.5);
	dry_gain = new gain_t(1.0);
	dry_delay = new circular_buffer_t();
	mixer = new mixer_t;
}

void simulation_t::reset(void) {
	input_buffer->reset();
	clipping_amp_input_filter->reset();
	clipping_amp_current_filter->reset();
	clipping_amp_ode->reset();
	tone_filter->reset();
	output_buffer->reset();
	dry_delay->clear();
}

simulation_t::~simulation_t() {
	delete input_gain;
	delete input_buffer;
	delete clipping_amp_input_filter;
	delete clipping_amp_current_filter;
	delete clipping_amp_ode;
	delete tone_filter;
	delete output_buffer;
	delete output_gain;
	delete dry_gain;
	delete dry_delay;
	delete mixer;
}

void simulation_t::set_drive(double drive) {
	clipping_amp_ode->drive = drive*drive*drive;
}

void simulation_t::set_tone(double tone) {
	tone = 1.0 - tone;
	tone = tone*tone*tone;
	tone_filter->tone = tone;
}

void simulation_t::set_level(double level) {
	dry_gain->level = 2.0*level*level;
	output_gain->level = 0.4*level;
	level = 1.0 - level;
	tone_filter->level = level;
}

void simulation_t::set_mix(double mix) {
	mixer->mix = mix;
}

double simulation_t::tick(int system_sample_rate, double input) {
	double signal = input;
	signal = input_gain->tick(signal);
	signal = input_buffer->tick(system_sample_rate, signal);
	signal = clipping_amp_input_filter->tick(system_sample_rate, signal);
	double vx = signal;
	signal = clipping_amp_current_filter->tick(system_sample_rate, signal);
	signal = 1.25818*clipping_amp_ode->tick(system_sample_rate, signal);
	signal += vx;
	signal = tone_filter->tick(system_sample_rate, signal);
	signal = output_buffer->tick(system_sample_rate, signal);	
	signal = output_gain->tick(signal);
	double dry = dry_gain->tick(input);
	dry_delay->pushSample(dry);
	dry_delay->popSample();
	int mult = system_sample_rate/44100;
	double delay = 2.34 + 1.36*(mult-1);
	signal = mixer->tick(system_sample_rate, dry_delay->delayed(delay), signal);
	return signal;
}

