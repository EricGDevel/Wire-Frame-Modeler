#include "effects.h"
#include "renderer.h"
#include "math.h"
#include <stddef.h>

//current idea for fog - znear, zfar, old_color, fog_color
// returns new color
Vec3 fog(Renderer *renderer, int idx, Vec4 modelColor){
  float t;
  if(renderer->zBuffer[idx] < renderer->settings->fogNear){
    t = 0;
  }else if(renderer->zBuffer[idx] > renderer->settings->fogFar){
    t = 1;
  }else{t = (renderer->zBuffer[idx] - renderer->settings->fogNear) / (renderer->settings->fogFar - renderer->settings->fogNear);}
  return (Vec3){LERP(modelColor.x, t, renderer->settings->fogColor.x),
                LERP(modelColor.y, t, renderer->settings->fogColor.y),
                LERP(modelColor.z, t, renderer->settings->fogColor.z)};
}
 
