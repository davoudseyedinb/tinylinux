#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <linux/fb.h>

int main() {
    int fb_fd = 0;
    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    long int screensize = 0;
    char *fbp = 0;

    // 1. Open the framebuffer device
    fb_fd = open("/dev/fb0", O_RDWR);
    if (fb_fd == -1) {
        perror("Error: cannot open framebuffer device");
        return 1;
    }

    // 2. Get fixed screen information (like line length)
    if (ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo) == -1) {
        perror("Error reading fixed information");
        close(fb_fd);
        return 2;
    }

    // 3. Get variable screen information (like resolution and bpp)
    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo) == -1) {
        perror("Error reading variable information");
        close(fb_fd);
        return 3;
    }

    printf("%dx%d, %dbpp\n", vinfo.xres, vinfo.yres, vinfo.bits_per_pixel);

    // 4. Calculate the size of the screen in bytes
    screensize = vinfo.xres * vinfo.yres * vinfo.bits_per_pixel / 8;

    // 5. Map the device to memory
    fbp = (char *)mmap(0, screensize, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
    if ((intptr_t)fbp == -1) {
        perror("Error: failed to map framebuffer name to memory");
        close(fb_fd);
        return 4;
    }

    // 6. Draw to the screen (Assuming 32-bit pixel depth: ARGB/XRGB)
    if (vinfo.bits_per_pixel == 32) {
        for (int y = 0; y < vinfo.yres; y++) {
            for (int x = 0; x < vinfo.xres; x++) {
                // Calculate memory location for this pixel
                long int location = (x + vinfo.xoffset) * (vinfo.bits_per_pixel / 8) +
                                    (y + vinfo.yoffset) * finfo.line_length;

                // Generate a gradient pattern
                unsigned char r = (x * 255) / vinfo.xres;
                unsigned char g = (y * 255) / vinfo.yres;
                unsigned char b = 128;

                // Write pixel values (usually Blue, Green, Red, Alpha order)
                fbp[location]     = b;
                fbp[location + 1] = g;
                fbp[location + 2] = r;
                fbp[location + 3] = 0;     // Transperency/Reserved
            }
        }
    } else {
        printf("This minimal example only supports 32bpp displays directly.\n");
    }

    // Clean up
    munmap(fbp, screensize);
    close(fb_fd);
    return 0;
}
