#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <linux/fb.h>

// Standard BMP Header structures (pragma pack prevents compiler padding)
#pragma pack(push, 1)
typedef struct {
    unsigned short type;       // Magic identifier: "BM"
    unsigned int   size;       // File size in bytes
    unsigned short reserved1;
    unsigned short reserved2;
    unsigned int   offset;     // Offset to image data
} BMPHeader;

typedef struct {
    unsigned int   size;       // Header size
    int            width;
    int            height;
    unsigned short planes;
    unsigned short bpp;        // Bits per pixel (e.g., 24 or 32)
    unsigned int   compression;
    unsigned int   image_size;
    int            x_ppm;
    int            y_ppm;
    unsigned int   num_colors;
    unsigned int   important_colors;
} BMPInfoHeader;
#pragma pack(pop)

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s <image.bmp>\n", argv[0]);
        return 1;
    }

    // 1. Open the BMP File
    FILE *fp = fopen(argv[1], "rb");
    if (!fp) {
        perror("Error opening BMP image");
        return 1;
    }

    BMPHeader header;
    BMPInfoHeader infoHeader;
    fread(&header, sizeof(BMPHeader), 1, fp);
    fread(&infoHeader, sizeof(BMPInfoHeader), 1, fp);

    if (header.type != 0x4D42) { // "BM" in hex
        printf("Error: Not a valid BMP file.\n");
        fclose(fp);
        return 1;
    }

    printf("Loading %s: %dx%d, %dbpp\n", argv[1], infoHeader.width, infoHeader.height, infoHeader.bpp);

    // 2. Open and Map Framebuffer
    int fb_fd = open("/dev/fb0", O_RDWR);
    if (fb_fd == -1) {
        perror("Error opening /dev/fb0");
        fclose(fp);
        return 1;
    }

    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo);
    ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo);

    long int screensize = vinfo.xres * vinfo.yres * vinfo.bits_per_pixel / 8;
    char *fbp = (char *)mmap(0, screensize, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);

    if (fbp == MAP_FAILED) {
        perror("Error: failed to map framebuffer to memory");
        close(fb_fd);
        fclose(fp);
        return 1;
    }

    // 3. Read and Map Pixels
    // Jump to the pixel data offset specified in the BMP header
    fseek(fp, header.offset, SEEK_SET);

    int bmp_bytes_per_pixel = infoHeader.bpp / 8;
    int fb_bytes_per_pixel = vinfo.bits_per_pixel / 8;

    // Handle upside-down row reading
    int is_inverted = (infoHeader.height > 0);
    int abs_height = abs(infoHeader.height);

    // Allocate row buffer for reading padding (BMP rows are padded to multiples of 4 bytes)
    int row_stride = (infoHeader.width * bmp_bytes_per_pixel + 3) & ~3;
    unsigned char *row_buffer = malloc(row_stride);

    for (int y = 0; y < abs_height; y++) {
        // Read a full row from the BMP file first (must always progress through the file)
        fread(row_buffer, 1, row_stride, fp);

        // Calculate target row on the framebuffer
        int target_y = is_inverted ? (abs_height - 1 - y) : y;

        // Skip drawing this row if it falls outside the visible screen bounds
        if (target_y >= vinfo.yres || target_y < 0) continue;

        for (int x = 0; x < infoHeader.width; x++) {
            if (x >= vinfo.xres) break; // Don't draw past screen width

            long int fb_location = (x + vinfo.xoffset) * fb_bytes_per_pixel +
            (target_y + vinfo.yoffset) * finfo.line_length;

            int bmp_location = x * bmp_bytes_per_pixel;

            // Copy BGR/BGRA data safely
            fbp[fb_location]     = row_buffer[bmp_location];     // Blue
            fbp[fb_location + 1] = row_buffer[bmp_location + 1]; // Green
            fbp[fb_location + 2] = row_buffer[bmp_location + 2]; // Red
            if (fb_bytes_per_pixel == 4) {
                fbp[fb_location + 3] = (bmp_bytes_per_pixel == 4) ? row_buffer[bmp_location + 3] : 0;
            }
        }
    }
    // Clean up
    free(row_buffer);
    munmap(fbp, screensize);
    close(fb_fd);
    fclose(fp);
    return 0;
}
