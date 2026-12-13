#include "vehicle_tire_forces.h"
#include <cstdlib>
#include <cmath>
using namespace cv::physics;
int main(){
    if(std::abs(suspension_bump(0.2,0.5,0.2)-0.1)>1e-12)return EXIT_FAILURE;
    if(suspension_load(0.5,0.5,0.2,1000,100,0,500)!=0)return EXIT_FAILURE;
    if(suspension_load(0.1,0.5,0.2,1000,100,0,500)!=500)return EXIT_FAILURE;
    if(tire_reaction(10,0,0.5,2,0.01)!=10)return EXIT_FAILURE;
    return EXIT_SUCCESS;
}
