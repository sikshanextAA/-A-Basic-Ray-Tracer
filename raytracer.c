#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <float.h> // For FLT_MAX

// --- Vector Math ---
typedef struct { float x, y, z; } Vec3;
Vec3 vec_add(Vec3 a, Vec3 b) { return (Vec3){a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 vec_sub(Vec3 a, Vec3 b) { return (Vec3){a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 vec_scale(Vec3 v, float s) { return (Vec3){v.x * s, v.y * s, v.z * s}; }
float vec_dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float vec_length(Vec3 v) { return sqrtf(vec_dot(v, v)); }
Vec3 vec_normalize(Vec3 v) { return vec_scale(v, 1.0f / vec_length(v)); }
Vec3 reflect(Vec3 I, Vec3 N) { return vec_sub(I, vec_scale(N, 2.0f * vec_dot(I, N))); }

// --- Scene Objects ---
typedef struct {
    Vec3 center;
    float radius;
    Vec3 color;
    float specular; // Shininess
    float reflective; // 0 to 1
} Sphere;

typedef struct { Vec3 origin, direction; } Ray;
typedef struct { Vec3 pos, color; } Light;

// --- Scene Definition ---
Sphere spheres[] = {
    {{0, -1, 3}, 1, {1, 0, 0}, 500, 0.2},     // Red, shiny, reflective
    {{-2, 0, 4}, 1, {0.2, 1, 0.2}, 500, 0.3}, // Green, shiny, reflective
    {{2, 0, 4}, 1, {0.2, 0.2, 1}, 10, 0.4},   // Blue, matte, reflective
    {{0,-10001,0}, 10000, {1,1,1}, 1000, 0.5} // Checkerboard "floor"
};
int num_spheres = 4;

Light lights[] = {
    {{-5, 5, -5}, {1, 1, 1}}, // White light
    {{5, 10, -5}, {0.5, 0.5, 1}}  // Blue light
};
int num_lights = 2;

// --- Ray Intersection ---
int intersect_sphere(Ray r, Sphere s, float *t) {
    Vec3 oc = vec_sub(r.origin, s.center);
    float b = 2.0f * vec_dot(oc, r.direction);
    float c = vec_dot(oc, oc) - s.radius * s.radius;
    float discriminant = b * b - 4 * c; // Simplified 'a' is 1
    if (discriminant < 0) return 0;
    float t0 = (-b - sqrtf(discriminant)) / 2.0f;
    if (t0 > 0.001f) { *t = t0; return 1; }
    return 0;
}

// --- Main Ray Tracing Logic ---
Vec3 cast_ray(Ray r, int depth) {
    if (depth > 4) return (Vec3){0, 0, 0}; // Stop recursion

    float closest_t = FLT_MAX;
    Sphere *hit_sphere = NULL;

    for (int i = 0; i < num_spheres; i++) {
        float t;
        if (intersect_sphere(r, &spheres[i], &t) && t < closest_t) {
            closest_t = t;
            hit_sphere = &spheres[i];
        }
    }

    if (!hit_sphere) return (Vec3){0.2, 0.7, 0.8}; // Sky color

    Vec3 hit_point = vec_add(r.origin, vec_scale(r.direction, closest_t));
    Vec3 normal = vec_normalize(vec_sub(hit_point, hit_sphere->center));
    Vec3 view_dir = vec_scale(r.direction, -1);
    
    Vec3 material_color = hit_sphere->color;
    // Checkerboard floor
    if (hit_sphere->radius > 1000) {
        int checker = (int)(floor(hit_point.x) + floor(hit_point.z)) & 1;
        material_color = checker ? (Vec3){0.1, 0.1, 0.1} : (Vec3){1, 1, 1};
    }

    Vec3 total_light = {0, 0, 0};

    for (int i = 0; i < num_lights; i++) {
        Vec3 light_dir = vec_normalize(vec_sub(lights[i].pos, hit_point));
        
        // Shadow check
        Ray shadow_ray = {vec_add(hit_point, vec_scale(normal, 0.001f)), light_dir};
        int in_shadow = 0;
        for (int j = 0; j < num_spheres; j++) {
            float t;
            if (intersect_sphere(shadow_ray, &spheres[j], &t) && t < vec_length(vec_sub(lights[i].pos, hit_point))) {
                in_shadow = 1;
                break;
            }
        }
        if (in_shadow) continue;

        // Diffuse (Lambertian)
        float diffuse = fmaxf(0.0f, vec_dot(normal, light_dir));
        
        // Specular (Phong)
        Vec3 reflect_dir = reflect(vec_scale(light_dir, -1), normal);
        float specular = powf(fmaxf(0.0f, vec_dot(reflect_dir, view_dir)), hit_sphere->specular);

        total_light.x += lights[i].color.x * (diffuse * material_color.x + specular);
        total_light.y += lights[i].color.y * (diffuse * material_color.y + specular);
        total_light.z += lights[i].color.z * (diffuse * material_color.z + specular);
    }

    // --- Reflection ---
    Vec3 reflected_color = {0, 0, 0};
    if (hit_sphere->reflective > 0) {
        Vec3 reflect_dir = reflect(r.direction, normal);
        Ray reflect_ray = {vec_add(hit_point, vec_scale(normal, 0.001f)), reflect_dir};
        reflected_color = cast_ray(reflect_ray, depth + 1);
    }
    
    // Combine local color with reflected color
    Vec3 final_color;
    final_color.x = total_light.x * (1 - hit_sphere->reflective) + reflected_color.x * hit_sphere->reflective;
    final_color.y = total_light.y * (1 - hit_sphere->reflective) + reflected_color.y * hit_sphere->reflective;
    final_color.z = total_light.z * (1 - hit_sphere->reflective) + reflected_color.z * hit_sphere->reflective;
    
    return final_color;
}

int main() {
    const int width = 800;
    const int height = 600;

    FILE *f = fopen("output_v2.ppm", "w");
    fprintf(f, "P3\n%d %d\n255\n", width, height);

    Vec3 camera_origin = {0, 0, -1};

    printf("Rendering new scene...\n");
    for (int j = 0; j < height; j++) {
        for (int i = 0; i < width; i++) {
            float x = (2 * (i + 0.5f) / width - 1) * tanf(M_PI / 4.0f) * width / height;
            float y = -(2 * (j + 0.5f) / height - 1) * tanf(M_PI / 4.0f);
            Vec3 ray_direction = vec_normalize((Vec3){x, y, 1});
            
            Ray r = {camera_origin, ray_direction};
            Vec3 c = cast_ray(r, 0);

            fprintf(f, "%d %d %d\n", (int)(fminf(1, c.x) * 255), (int)(fminf(1, c.y) * 255), (int)(fminf(1, c.z) * 255));
        }
    }
    fclose(f);
    printf("Done! Image saved to output_v2.ppm\n");

    return 0;
}