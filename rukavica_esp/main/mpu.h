#ifndef MPU_H
#define MPU_H

void mpu_init(void);
void mpu_citaj(float *ax, float *ay, float *az, float *gx, float *gy, float *gz);

#endif