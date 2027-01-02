#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include "camera.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <sstream>
#include "shaders.h"
#include "vertexbuffer.h"
#include <time.h>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include "objecthandler.h"
#include "computeshader.h"
#include "SSBO.h"
#include "bvh.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "model.h"
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize2.h"
#include "texturebuffer.h"

#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"

#include "lodepng/lodepng.h"

#include <filesystem>

using namespace std;

float quadVertices[] = {  
    -1.0f,  1.0f,  0.0f, 1.0f,
    -1.0f, -1.0f,  0.0f, 0.0f,
     1.0f, -1.0f,  1.0f, 0.0f,

    -1.0f,  1.0f,  0.0f, 1.0f,
     1.0f, -1.0f,  1.0f, 0.0f,
     1.0f,  1.0f,  1.0f, 1.0f
};

// Utility Functions

inline float random_float() {
    // Returns a random real in [0,1].
    return rand() / (RAND_MAX + 1.0);
}

inline float random_float(double min, double max) {
    // Returns a random real in [min,max].
    return min + (max-min)*random_float();
}

double AspectRatio = 16.0/9.0;
unsigned int WIDTH = 300;
unsigned int HEIGHT = float(WIDTH) / AspectRatio;
unsigned int WinWIDTH = 1200;
unsigned int WinHEIGHT = float(WinWIDTH) / AspectRatio;
float zNear = 0.1f, zFar = 100.0f;
//Shadows
const unsigned int ShadowWIDTH = 1024, ShadowHEIGHT = 1024;

float FOV = 100.0;
float DeltaTime, LastFrame;
unsigned int FPSCounter, ShownFPS;
int FrameIndex = 0;
int iterationNum = 0;
int TempAccType = 0;
float ShiftSize = 0.5;

float startGBuffer, endGBuffer, deltaGBuffer;

float startRaster, endRaster, deltaRaster;

float startRaytrace, endRaytrace, deltaRaytrace;

float startDenoise, endDenoise, deltaDenoise;

enum class Output {
    Raster,
    Raytrace,
    Combined,
    Comparison
};

Output OutputType = Output::Combined;

Camera CameraMain(glm::vec3(0.0, 0.0, 5.05));

void framebufferSizeCallback(GLFWwindow *window, int width, int height) {
    WinWIDTH = width;
    WinHEIGHT = height;
    glViewport(0, 0, width, height);
}

void processInput(GLFWwindow *window, Camera &camera) { //Spaghetti code GO
    const float cameraSpeed = 2.5f;
    if(glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
        FrameIndex = 0;
    }
    bool movements[6] = {false}; //W:0 S:1 A:2 D:3 SPACE:4 CONTROL:5
    if(glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
        movements[0] = true;
        FrameIndex = 0;
    }
    if(glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
        movements[1] = true;
        FrameIndex = 0;
    }
    if(glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
        movements[2] = true;
        FrameIndex = 0;
    }
    if(glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
        movements[3] = true;
        FrameIndex = 0;
    }
    if(glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) {
        movements[4] = true;
        FrameIndex = 0;
    }
    if(glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) {
        movements[5] = true;
        FrameIndex = 0;
    }
    camera.keyboardprocess(movements, DeltaTime, cameraSpeed);

    if (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS) {
        OutputType = Output::Raster;
    }
    if (glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS) {
        OutputType = Output::Raytrace;
    }
    if (glfwGetKey(window, GLFW_KEY_3) == GLFW_PRESS) {
        OutputType = Output::Combined;
    }
    if (glfwGetKey(window, GLFW_KEY_4) == GLFW_PRESS) {
        OutputType = Output::Comparison;
    }
}

float LastX = -1.0, LastY = -1.0;

int MouseLastFrameClicked;

void mouseCallback(GLFWwindow *window, double xpos, double ypos) {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantCaptureMouse) {
        LastX = xpos;
        LastY = ypos;
        return;
    }

    float xoffset = 0;
    float yoffset = 0;
    if (LastX != -1.0 && LastY != -1.0) {
        xoffset = xpos - LastX;
        yoffset = LastY - ypos;
    }
    
    LastX = xpos;
    LastY = ypos;

    if (MouseLastFrameClicked == GLFW_PRESS) {
        CameraMain.mouseprocess(xoffset, yoffset, GL_TRUE);
        FrameIndex = 0;
    }

    MouseLastFrameClicked = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT);
}

void scrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantCaptureMouse) return;
    FOV -= (float)yoffset;
    if (FOV < 1.0f)
        FOV = 1.0f;
    if (FOV > 170.0f)
        FOV = 170.0f;
    FrameIndex = 0;
}

int main () {
    srand(time(0));

    if (!glfwInit()) {
        cerr << "GLFW initialization failure\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow *window = glfwCreateWindow(WinWIDTH, WinHEIGHT, "Raytracer", NULL, NULL);
    if (!window) {
        cerr << "GLFW window creation failure\n";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);

    glfwSwapInterval(0);

    GLFWmonitor *monitor = glfwGetPrimaryMonitor();
    GLFWvidmode *mode = const_cast<GLFWvidmode*>(glfwGetVideoMode(monitor));
    glfwSetWindowPos(window, (mode->width - WinWIDTH)/2, (mode->height - WinHEIGHT)/2);

    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);  
    glfwSetCursorPosCallback(window, mouseCallback);
    CameraMain.mouseprocess(0, 0, GL_TRUE);

    glfwSetScrollCallback(window, scrollCallback);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        cerr << "GLAD initialization failure\n";
        glfwTerminate();
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // Optional

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 430 core");

    //  Framebuffer setup

    glViewport(0, 0, WIDTH, HEIGHT);

    // PASS 1: G-BUFFER

    GLuint gBufferFBO;

    glGenFramebuffers(1, &gBufferFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, gBufferFBO);

    GLuint gPosition, gNormal, gAlbedo, gRoughness, gIsDielectric, gIOR, gIsEmissor, gMotion, gDepth;

    //  gPosition
    glGenTextures(1, &gPosition);
    glBindTexture(GL_TEXTURE_2D, gPosition);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gPosition, 0);

    //  gNormal
    glGenTextures(1, &gNormal);
    glBindTexture(GL_TEXTURE_2D, gNormal);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, gNormal, 0);

    //  gAlbedo
    glGenTextures(1, &gAlbedo);
    glBindTexture(GL_TEXTURE_2D, gAlbedo);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, gAlbedo, 0);

    //  gRoughness
    glGenTextures(1, &gRoughness);
    glBindTexture(GL_TEXTURE_2D, gRoughness);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, WIDTH, HEIGHT, 0, GL_RED, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_TEXTURE_2D, gRoughness, 0);

    //  gIsDielectric
    glGenTextures(1, &gIsDielectric);
    glBindTexture(GL_TEXTURE_2D, gIsDielectric);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, WIDTH, HEIGHT, 0, GL_RED, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT4, GL_TEXTURE_2D, gIsDielectric, 0);

    //  gIOR
    glGenTextures(1, &gIOR);
    glBindTexture(GL_TEXTURE_2D, gIOR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, WIDTH, HEIGHT, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT5, GL_TEXTURE_2D, gIOR, 0);  
    
    //  gIsEmissor
    glGenTextures(1, &gIsEmissor);
    glBindTexture(GL_TEXTURE_2D, gIsEmissor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, WIDTH, HEIGHT, 0, GL_RED, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT6, GL_TEXTURE_2D, gIsEmissor, 0);

    //  gMotion
    glGenTextures(1, &gMotion);
    glBindTexture(GL_TEXTURE_2D, gMotion);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, WIDTH, HEIGHT, 0, GL_RG, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT7, GL_TEXTURE_2D, gMotion, 0);

    //  gDepth
    glGenTextures(1, &gDepth);
    glBindTexture(GL_TEXTURE_2D, gDepth);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, WIDTH, HEIGHT, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, gDepth, 0);

    GLuint gBufferAttachments[8] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3, GL_COLOR_ATTACHMENT4, GL_COLOR_ATTACHMENT5, GL_COLOR_ATTACHMENT6, GL_COLOR_ATTACHMENT7};
    glDrawBuffers(8, gBufferAttachments);
    
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        cerr << "G-Buffer FBO is incomplete" << endl;
        return 1;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    Shader gBufferShader("shader/gBuffer.vert", "shader/gBuffer.frag");

    // PASS 1.5: PRIOR FRAME TEXTURE CREATION

    GLuint prevBufferFBO;

    glGenFramebuffers(1, &prevBufferFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, prevBufferFBO);

    /*
    check this out
        Our history buffers include
        temporally integrated color and color moment data along with the
        prior frame’s depths, normals, and mesh IDs. 
    you better listen to the paper
    in total, 5 textures + 1 required renderbuffer
    */
    
    GLuint 
        prevIntegratedColour, //integrated color is the final texture after temporal accumulation, then sent as a history texture output in the soon to come SVGF buffer
        prevFirstMoment, //color moment is all textures accumulated, but without temporal accumulation
        prevSecondMoment, //first moment but squared
        prevDepth, //previous depth
        prevNormal, //previous normal
        prevFBODepth; //required for fbo to be complete
    
    //  prevIntegratedColour
    glGenTextures(1, &prevIntegratedColour);
    glBindTexture(GL_TEXTURE_2D, prevIntegratedColour);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    //this will be taken as an output for the denoiser after temporal accumulation

    //  prevFirstMoment
    glGenTextures(1, &prevFirstMoment);
    glBindTexture(GL_TEXTURE_2D, prevFirstMoment);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, WIDTH, HEIGHT, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, prevFirstMoment, 0);

    //  prevSecondMoment
    glGenTextures(1, &prevSecondMoment);
    glBindTexture(GL_TEXTURE_2D, prevSecondMoment);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, WIDTH, HEIGHT, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, prevSecondMoment, 0);

    //  prevDepth
    glGenTextures(1, &prevDepth);
    glBindTexture(GL_TEXTURE_2D, prevDepth);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, WIDTH, HEIGHT, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, prevDepth, 0);

    //  prevNormal
    glGenTextures(1, &prevNormal);
    glBindTexture(GL_TEXTURE_2D, prevNormal);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_TEXTURE_2D, prevNormal, 0);

    //  prevFBODepth
    glGenRenderbuffers(1, &prevFBODepth);
    glBindRenderbuffer(GL_RENDERBUFFER, prevFBODepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, WIDTH, HEIGHT);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, prevFBODepth);

    GLuint prevBufferAttachments[4] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3};
    glDrawBuffers(4, prevBufferAttachments);
    
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        cerr << "Prior frame data FBO is incomplete: Error code 0x" << hex << glCheckFramebufferStatus(GL_FRAMEBUFFER) << endl;
        return 1;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    Shader prevBufferShader("shader/prevBuffer.vert", "shader/prevBuffer.frag");

    // PASS 2: RASTERIZATION & DIRECT LIGHT

    GLuint RasterFBO;

    glGenFramebuffers(1, &RasterFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, RasterFBO);

    GLuint RasterOutput;

    glGenTextures(1, &RasterOutput);
    glBindTexture(GL_TEXTURE_2D, RasterOutput);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, RasterOutput, 0);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        cerr << "Rasterizer FBO is incomplete" << endl;
        return 1;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    Shader RasterShader("shader/raster.vert", "shader/raster.frag");

    RasterLightArray RasterLightHandler(RasterShader, "pointLights");

    // PASS 2.5: SHADOWS

    //Depth FBO creation
    GLuint DepthMapFBO;
    glGenFramebuffers(1, &DepthMapFBO);

    //Uses cubemap for point shadow tracing
    GLuint DepthCubemap;
    glGenTextures(1, &DepthCubemap);

    glBindTexture(GL_TEXTURE_CUBE_MAP, DepthCubemap);
    for (int i = 0; i < 6; i++) { //Initializes each face
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_DEPTH_COMPONENT, ShadowWIDTH, ShadowHEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    }
    //Sets parameters
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    
    //Attach as depth
    glBindFramebuffer(GL_FRAMEBUFFER, DepthMapFBO);
    glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, DepthCubemap, 0);
    //Telling it not to render colour
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    //Shadow renderer creation
    GLuint ShadowRenderFBO;
    glGenFramebuffers(1, &ShadowRenderFBO);

    glBindFramebuffer(GL_FRAMEBUFFER, ShadowRenderFBO);

    GLuint ShadowRenderTexture;
    glGenTextures(1, &ShadowRenderTexture);
    glBindTexture(GL_TEXTURE_2D, ShadowRenderTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ShadowRenderTexture, 0);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        cerr << "Shadow FBO is incomplete: Error code 0x" << hex << glCheckFramebufferStatus(GL_FRAMEBUFFER) << endl;
        return 1;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    Shader ShadowGenShader("shader/shadows.vert", "shader/shadows.frag", "shader/shadows.geom");

    Shader ShadowRendererShader("shader/shadowsrender.vert", "shader/shadowsrender.frag");

    // PASS 3: RAYTRACING & INDIRECT LIGHT

    GLuint RaytraceCurrColour;
    glGenTextures(1, &RaytraceCurrColour);

    glBindTexture(GL_TEXTURE_2D, RaytraceCurrColour);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    ComputeShader RaytraceShader("shader/raytrace.comp");

    // PASS 4: ACCUMULATION PASS

    GLuint AccumFBO;
    glGenFramebuffers(1, &AccumFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, AccumFBO);

    GLuint DisplayOutput;

    glGenTextures(1, &DisplayOutput);
    glBindTexture(GL_TEXTURE_2D, DisplayOutput);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, DisplayOutput, 0);

    GLenum AccumBufferAttachments[1] = {GL_COLOR_ATTACHMENT0};
    glDrawBuffers(1, AccumBufferAttachments);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        cerr << "Accumulation FBO is incomplete: Error code 0x" << hex << glCheckFramebufferStatus(GL_FRAMEBUFFER) << endl;
        return 1;
    }
    
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    Shader AccumShader("shader/accumulation.vert", "shader/accumulation.frag");

    // PASS 4.5: MOMENT ACCUMULATION
    
    ComputeShader MomentsShader("shader/moments.comp");

    GLuint AccumulatedFirstMoment, AccumulatedSecondMoment;

    glGenTextures(1, &AccumulatedFirstMoment);
    glBindTexture(GL_TEXTURE_2D, AccumulatedFirstMoment);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, WIDTH, HEIGHT, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenTextures(1, &AccumulatedSecondMoment);
    glBindTexture(GL_TEXTURE_2D, AccumulatedSecondMoment);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, WIDTH, HEIGHT, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // PASS 5: DENOISING (using Spatiotemporal Variance-Guided Filtering)

    ComputeShader SVGFShader("shader/svgf.comp");

    GLuint IntegratedColour;

    glGenTextures(1, &IntegratedColour);
    glBindTexture(GL_TEXTURE_2D, IntegratedColour);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLuint AtrousA, AtrousB; //one will be reading, one will be for writing

    glGenTextures(1, &AtrousA);
    glBindTexture(GL_TEXTURE_2D, AtrousA);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenTextures(1, &AtrousB);
    glBindTexture(GL_TEXTURE_2D, AtrousB);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, WIDTH, HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLuint VarianceA, VarianceB; //one will be reading, one will be for writing

    glGenTextures(1, &VarianceA);
    glBindTexture(GL_TEXTURE_2D, VarianceA);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, WIDTH, HEIGHT, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenTextures(1, &VarianceB);
    glBindTexture(GL_TEXTURE_2D, VarianceB);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, WIDTH, HEIGHT, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glBindTexture(GL_TEXTURE_2D, 0);

    // FINAL PASS: DISPLAY PASS

    Shader OutputShader("shader/output.vert", "shader/output.frag");

    VertexBuffer BufferQuad(&quadVertices, sizeof(quadVertices), GL_STATIC_DRAW);
    BufferQuad.addAttribute(0, 2, GL_FLOAT, 4, 0);
    BufferQuad.addAttribute(1, 2, GL_FLOAT, 4, 2);

    //CORNELL BOX

    /*std::vector<Object> Objects;

    ComputeObjectArray uObjects(Objects);

    Triangle tempTri;
    
    tempTri.v0.Position = glm::vec3(1,2.49,-1); tempTri.v1.Position = glm::vec3(-1,2.49,-1); tempTri.v2.Position = glm::vec3(1,2.49,1);
    tempTri.v0.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, -1.0, 0.0);
    uObjects.addTriangleEmission(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(4.0));
    tempTri.v0.Position = glm::vec3(-1,2.49,-1); tempTri.v1.Position = glm::vec3(1,2.49,1); tempTri.v2.Position = glm::vec3(-1,2.49,1);
    tempTri.v0.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, -1.0, 0.0);
    uObjects.addTriangleEmission(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(4.0));

    tempTri.v0.Position = glm::vec3(2.5,2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,2.5,2.5); tempTri.v2.Position = glm::vec3(-2.5,2.5,-2.5);
    tempTri.v0.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, -1.0, 0.0);
    uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);
    tempTri.v0.Position = glm::vec3(-2.5,2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,2.5,2.5); tempTri.v2.Position = glm::vec3(-2.5,2.5,2.5);
    tempTri.v0.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, -1.0, 0.0);
    uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);

    tempTri.v0.Position = glm::vec3(2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(-2.5,-2.5,-2.5); tempTri.v2.Position = glm::vec3(2.5,-2.5,2.5);
    tempTri.v0.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, 1.0, 0.0);
    uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);
    tempTri.v0.Position = glm::vec3(-2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(-2.5,-2.5,2.5); tempTri.v2.Position = glm::vec3(2.5,-2.5,2.5);
    tempTri.v0.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, 1.0, 0.0);
    uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);

    tempTri.v0.Position = glm::vec3(2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,2.5,-2.5); tempTri.v2.Position = glm::vec3(-2.5,-2.5,-2.5);
    tempTri.v0.Normal = glm::vec3(0.0, 0.0, 1.0); tempTri.v1.Normal = glm::vec3(0.0, 0.0, 1.0); tempTri.v2.Normal = glm::vec3(0.0, 0.0, 1.0);
    uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);
    tempTri.v0.Position = glm::vec3(-2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,2.5,-2.5); tempTri.v2.Position = glm::vec3(-2.5,2.5,-2.5);
    tempTri.v0.Normal = glm::vec3(0.0, 0.0, 1.0); tempTri.v1.Normal = glm::vec3(0.0, 0.0, 1.0); tempTri.v2.Normal = glm::vec3(0.0, 0.0, 1.0);
    uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);

    tempTri.v0.Position = glm::vec3(2.5,2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,-2.5,-2.5); tempTri.v2.Position = glm::vec3(2.5,2.5,2.5);
    tempTri.v0.Normal = glm::vec3(-1.0, 0.0, 0.0); tempTri.v1.Normal = glm::vec3(-1.0, 0.0, 0.0); tempTri.v2.Normal = glm::vec3(-1.0, 0.0, 0.0);
    uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(0.0, 1.0, 0.0), 1.0);
    tempTri.v0.Position = glm::vec3(2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,-2.5,2.5); tempTri.v2.Position = glm::vec3(2.5,2.5,2.5);
    tempTri.v0.Normal = glm::vec3(-1.0, 0.0, 0.0); tempTri.v1.Normal = glm::vec3(-1.0, 0.0, 0.0); tempTri.v2.Normal = glm::vec3(-1.0, 0.0, 0.0);
    uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(0.0, 1.0, 0.0), 1.0);

    tempTri.v0.Position = glm::vec3(-2.5,2.5,-2.5); tempTri.v1.Position = glm::vec3(-2.5,2.5,2.5); tempTri.v2.Position = glm::vec3(-2.5,-2.5,-2.5);
    tempTri.v0.Normal = glm::vec3(1.0, 0.0, 0.0); tempTri.v1.Normal = glm::vec3(1.0, 0.0, 0.0); tempTri.v2.Normal = glm::vec3(1.0, 0.0, 0.0);
    uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0, 0.0, 0.0), 1.0);
    tempTri.v0.Position = glm::vec3(-2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(-2.5,2.5,2.5); tempTri.v2.Position = glm::vec3(-2.5,-2.5,2.5);
    tempTri.v0.Normal = glm::vec3(1.0, 0.0, 0.0); tempTri.v1.Normal = glm::vec3(1.0, 0.0, 0.0); tempTri.v2.Normal = glm::vec3(1.0, 0.0, 0.0);
    uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0, 0.0, 0.0), 1.0);

    int steps = 4;
    for (int i = 0; i < steps; i++) {
        float offset = (-2.5 + (5.0 / (float(steps)) / 4.0)) + float(i) * (5.0 / float(steps));
        cout << offset << endl;
        tempTri.v0.Position = glm::vec3((5.0 / (float(steps)) / 4.0) + offset,0,-0.5); tempTri.v1.Position = glm::vec3(-(5.0 / (float(steps)) / 4.0) + offset,0,-0.5); tempTri.v2.Position = glm::vec3((5.0 / (float(steps)) / 4.0) + offset,0,0.5);
        tempTri.v0.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, 1.0, 0.0);
        uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), float(i) / float(steps));
        tempTri.v0.Position = glm::vec3(-(5.0 / (float(steps)) / 4.0) + offset,0,-0.5); tempTri.v1.Position = glm::vec3(-(5.0 / (float(steps)) / 4.0) + offset,0,0.5); tempTri.v2.Position = glm::vec3((5.0 / (float(steps)) / 4.0) + offset,0,0.5);
        tempTri.v0.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, 1.0, 0.0);
        uObjects.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), float(i) / float(steps));
    }

    BVH mainBVH(Objects);

    GBufferManager gBufferHandler(gBufferShader, uObjects.Objects, false);*/

    Model model("assets/backpack2.obj");

    Triangle tempTri;
    
    tempTri.v0.Position = glm::vec3(1,2.49,-1); tempTri.v1.Position = glm::vec3(-1,2.49,-1); tempTri.v2.Position = glm::vec3(1,2.49,1);
    tempTri.v0.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, -1.0, 0.0);
    model.objectHandler.addTriangleEmission(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(4.0));
    tempTri.v0.Position = glm::vec3(-1,2.49,-1); tempTri.v1.Position = glm::vec3(1,2.49,1); tempTri.v2.Position = glm::vec3(-1,2.49,1);
    tempTri.v0.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, -1.0, 0.0);
    model.objectHandler.addTriangleEmission(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(4.0));

    tempTri.v0.Position = glm::vec3(2.5,2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,2.5,2.5); tempTri.v2.Position = glm::vec3(-2.5,2.5,-2.5);
    tempTri.v0.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, -1.0, 0.0);
    model.objectHandler.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);
    tempTri.v0.Position = glm::vec3(-2.5,2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,2.5,2.5); tempTri.v2.Position = glm::vec3(-2.5,2.5,2.5);
    tempTri.v0.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, -1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, -1.0, 0.0);
    model.objectHandler.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);

    tempTri.v0.Position = glm::vec3(2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(-2.5,-2.5,-2.5); tempTri.v2.Position = glm::vec3(2.5,-2.5,2.5);
    tempTri.v0.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, 1.0, 0.0);
    model.objectHandler.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);
    tempTri.v0.Position = glm::vec3(-2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(-2.5,-2.5,2.5); tempTri.v2.Position = glm::vec3(2.5,-2.5,2.5);
    tempTri.v0.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v1.Normal = glm::vec3(0.0, 1.0, 0.0); tempTri.v2.Normal = glm::vec3(0.0, 1.0, 0.0);
    model.objectHandler.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);

    tempTri.v0.Position = glm::vec3(2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,2.5,-2.5); tempTri.v2.Position = glm::vec3(-2.5,-2.5,-2.5);
    tempTri.v0.Normal = glm::vec3(0.0, 0.0, 1.0); tempTri.v1.Normal = glm::vec3(0.0, 0.0, 1.0); tempTri.v2.Normal = glm::vec3(0.0, 0.0, 1.0);
    model.objectHandler.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);
    tempTri.v0.Position = glm::vec3(-2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,2.5,-2.5); tempTri.v2.Position = glm::vec3(-2.5,2.5,-2.5);
    tempTri.v0.Normal = glm::vec3(0.0, 0.0, 1.0); tempTri.v1.Normal = glm::vec3(0.0, 0.0, 1.0); tempTri.v2.Normal = glm::vec3(0.0, 0.0, 1.0);
    model.objectHandler.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0), 1.0);

    tempTri.v0.Position = glm::vec3(2.5,2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,-2.5,-2.5); tempTri.v2.Position = glm::vec3(2.5,2.5,2.5);
    tempTri.v0.Normal = glm::vec3(-1.0, 0.0, 0.0); tempTri.v1.Normal = glm::vec3(-1.0, 0.0, 0.0); tempTri.v2.Normal = glm::vec3(-1.0, 0.0, 0.0);
    model.objectHandler.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(0.0, 1.0, 0.0), 1.0);
    tempTri.v0.Position = glm::vec3(2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(2.5,-2.5,2.5); tempTri.v2.Position = glm::vec3(2.5,2.5,2.5);
    tempTri.v0.Normal = glm::vec3(-1.0, 0.0, 0.0); tempTri.v1.Normal = glm::vec3(-1.0, 0.0, 0.0); tempTri.v2.Normal = glm::vec3(-1.0, 0.0, 0.0);
    model.objectHandler.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(0.0, 1.0, 0.0), 1.0);

    tempTri.v0.Position = glm::vec3(-2.5,2.5,-2.5); tempTri.v1.Position = glm::vec3(-2.5,2.5,2.5); tempTri.v2.Position = glm::vec3(-2.5,-2.5,-2.5);
    tempTri.v0.Normal = glm::vec3(1.0, 0.0, 0.0); tempTri.v1.Normal = glm::vec3(1.0, 0.0, 0.0); tempTri.v2.Normal = glm::vec3(1.0, 0.0, 0.0);
    model.objectHandler.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0, 0.0, 0.0), 1.0);
    tempTri.v0.Position = glm::vec3(-2.5,-2.5,-2.5); tempTri.v1.Position = glm::vec3(-2.5,2.5,2.5); tempTri.v2.Position = glm::vec3(-2.5,-2.5,2.5);
    tempTri.v0.Normal = glm::vec3(1.0, 0.0, 0.0); tempTri.v1.Normal = glm::vec3(1.0, 0.0, 0.0); tempTri.v2.Normal = glm::vec3(1.0, 0.0, 0.0);
    model.objectHandler.addTriangle(tempTri.v0, tempTri.v1, tempTri.v2, glm::vec3(1.0, 0.0, 0.0), 1.0);

    GBufferManager gBufferHandler(gBufferShader, model.objectHandler.Objects, true);

    BVH mainBVH(model.GetObjectVector());
    mainBVH.Build();
    mainBVH.Flatten();

    std::cout << "BVH Statistics" << std::endl;
    std::cout << "Nodes: " << mainBVH.GetBVH().size() << std::endl;
    std::cout << "Triangles: " << mainBVH.GetData().size() << std::endl;
    std::cout << "TriIndices: " << mainBVH.GetTriIndices().size() << std::endl;

    auto& flat = mainBVH.GetBVH();
    for (int i = 0; i < std::min(10, (int)flat.size()); i++) {
        std::cout << "Node " << i << ": "
                  << "Min=(" << flat[i].BBMin.x << ", " << flat[i].BBMin.y << ", " << flat[i].BBMin.z << "), "
                  << "Max=(" << flat[i].BBMax.x << ", " << flat[i].BBMax.y << ", " << flat[i].BBMax.z << "), "
                  << "Left=" << flat[i].LeftChild_or_Count << ", "
                  << "Right=" << flat[i].RightChild_or_Start << std::endl;
    }

    ShaderStorageBuffer BVHBuffer(mainBVH.GetBVH().data(), mainBVH.GetBVH().size() * sizeof(FlatNode), GL_STATIC_DRAW);
    ShaderStorageBuffer TriangleIndices(mainBVH.GetTriIndices().data(), mainBVH.GetTriIndices().size() * sizeof(int), GL_STATIC_DRAW);
    ShaderStorageBuffer ObjectData(mainBVH.GetData().data(), mainBVH.GetData().size() * sizeof(Object), GL_STATIC_DRAW);
    //ShaderStorageBuffer EmissionData(uObjects.LightIndices.data(), uObjects.LightIndices.size() * sizeof(int), GL_STATIC_DRAW);
    RaytraceShader.bind();

    RaytraceShader.setInt("gPosition", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, gPosition);

    RaytraceShader.setInt("gNormal", 1);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, gNormal);

    RaytraceShader.setInt("gAlbedo", 2);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, gAlbedo);

    RaytraceShader.setInt("gRoughness", 3);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, gRoughness);

    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_2D, gIsDielectric);
    RaytraceShader.setInt("gIsDielectric", 4);
    
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, gIOR);
    RaytraceShader.setInt("gIOR", 5);

    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D, gIsEmissor);
    RaytraceShader.setInt("gIsEmissor", 6);

    BVHBuffer.bindToShader(0);
    TriangleIndices.bindToShader(1);
    ObjectData.bindToShader(2);
    
    RaytraceShader.setInt("EmissorSize", model.objectHandler.LightIndices.size());
    //RaytraceShader.setInt("EmissorSize", uObjects.LightIndices.size());

    glm::mat4 prevView(glm::mat4(1.0)), prevProjection(glm::mat4(1.0));

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        processInput(window, CameraMain);
        FrameIndex++;

        if (FrameIndex == 1) {
            const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            glBindTexture(GL_TEXTURE_2D, RaytraceCurrColour);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1, 1, GL_RGBA, GL_FLOAT, black);
            glBindTexture(GL_TEXTURE_2D, 0);
        }

        float CurrentFrame = glfwGetTime();
        DeltaTime = CurrentFrame - LastFrame;
        if (floor(CurrentFrame) != floor(LastFrame)) {
            ShownFPS = FPSCounter;
            FPSCounter = 0;
        }
        LastFrame = CurrentFrame;

        stringstream titlestring;
        titlestring << "Cornbread Program (FPS: " << ShownFPS << ", Frame index: " << FrameIndex << ", Rendering type: ";
        switch (OutputType) {
            case Output::Raster:
                titlestring << "Raster"; 
                break;
            case Output::Raytrace:
                titlestring << "Raytracing"; 
                break;
            case Output::Combined:
                titlestring << "Combined"; 
                break;
            case Output::Comparison:
                titlestring << "Comparison"; 
                break;
            default:
                titlestring << "Unknown"; 
                break;
        }
        titlestring << ")";

        glfwSetWindowTitle(window, titlestring.str().c_str()); 

        //cout << "Delta: " << DeltaTime * 1000 << " ms" << endl;

        glm::mat4 projection = glm::mat4(1.0f);
        projection = glm::perspective((float)glm::radians(FOV), (float)AspectRatio, zNear, zFar);
        // TAA by shifting projection matrix by subpixel globally
        projection[2][0] += random_float(-1.0, 1.0) * ShiftSize / WIDTH;
        projection[2][1] += random_float(-1.0, 1.0) * ShiftSize / HEIGHT;

        CameraMain.updateCamera();
        
        glm::mat4 view = CameraMain.calculateView();

        //updating previous texture data for denoising (pre-pass pass??)

        glViewport(0, 0, WIDTH, HEIGHT);

        glBindFramebuffer(GL_FRAMEBUFFER, prevBufferFBO);

        prevBufferShader.use();

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gNormal);
        prevBufferShader.setInt("gNormal", 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, gDepth);
        prevBufferShader.setInt("gDepth", 1);

        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, RaytraceCurrColour);
        prevBufferShader.setInt("RaytraceCurrColour", 2);

        BufferQuad.bind();

        glDrawArrays(GL_TRIANGLES, 0, 6);

        //Pass 1

        startGBuffer = glfwGetTime();

        glBindFramebuffer(GL_FRAMEBUFFER, gBufferFBO);
        glClearColor(0.0, 0.0, 0.0, 1.0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        gBufferShader.use();

        glm::mat4 matmodel = glm::mat4(1.0f);
        gBufferShader.setMat4("model", matmodel);
        gBufferShader.setMat4("view", view);
        gBufferShader.setMat4("projection", projection);
        gBufferShader.setMat4("prevView", prevView);
        gBufferShader.setMat4("prevProjection", prevProjection);
        gBufferShader.setVec2("Resolution", glm::vec2(WIDTH, HEIGHT));

        glm::mat3 normalMatrix = glm::mat3(glm::transpose(glm::inverse(matmodel)));
        gBufferShader.setMat3("normalMatrix", normalMatrix);

        gBufferHandler.bindTextures(model.GetTextureArrayID());
        
        gBufferHandler.draw();

        endGBuffer = glfwGetTime();

        glDisable(GL_DEPTH_TEST);

        prevView = view;
        prevProjection = projection;

        //Pass 2

        startRaster = glfwGetTime();

        glBindFramebuffer(GL_FRAMEBUFFER, RasterFBO);
        glClearColor(0.0, 0.0, 0.0, 1.0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        
        RasterShader.use();

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gPosition);
        RasterShader.setInt("gPosition", 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, gNormal);
        RasterShader.setInt("gNormal", 1);

        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, gAlbedo);
        RasterShader.setInt("gAlbedo", 2);

        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, gRoughness);
        RasterShader.setInt("gRoughness", 3);

        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, gIsDielectric);
        RasterShader.setInt("gIsDielectric", 4);

        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, gIOR);
        RasterShader.setInt("gIOR", 5);

        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, gIsEmissor);
        RasterShader.setInt("gIsEmissor", 6);

        RasterShader.setVec3("viewPos", CameraMain.position);

        glm::vec3 LightPosTmp = glm::vec3(0.0f, 2.49, 0.0f);// REMOVE AFTER SHADOW IMPLEMENTED because this is hardcoding

        RasterLightHandler.addLightPoint(0, LightPosTmp, glm::vec3(3.0), 1.0f, 0.09f, 0.032f);
        //RasterLightHandler.addLightSpotlight(1, CameraMain.position, CameraMain.front, glm::vec3(1.0), 1.0, 1.10, 1.0f, 0.09f, 0.032f);

        BufferQuad.bind();
        glDrawArrays(GL_TRIANGLES, 0, 6);

        endRaster = glfwGetTime();

        //Pass 2.5

        //Creation of cubemap matrices
        glm::mat4 ShadowProjection = glm::perspective(glm::radians(90.0f), float(AspectRatio), zNear, zFar);
        std::vector<glm::mat4> ShadowTransforms;
        ShadowTransforms.push_back(ShadowProjection * glm::lookAt(LightPosTmp, LightPosTmp + glm::vec3(1.0, 0.0, 0.0), glm::vec3(0.0, -1.0, 0.0)));
        ShadowTransforms.push_back(ShadowProjection * glm::lookAt(LightPosTmp, LightPosTmp + glm::vec3(-1.0, 0.0, 0.0), glm::vec3(0.0, -1.0, 0.0)));
        ShadowTransforms.push_back(ShadowProjection * glm::lookAt(LightPosTmp, LightPosTmp + glm::vec3(0.0, 1.0, 0.0), glm::vec3(0.0, 0.0, 1.0)));
        ShadowTransforms.push_back(ShadowProjection * glm::lookAt(LightPosTmp, LightPosTmp + glm::vec3(0.0, -1.0, 0.0), glm::vec3(0.0, 0.0, -1.0)));
        ShadowTransforms.push_back(ShadowProjection * glm::lookAt(LightPosTmp, LightPosTmp + glm::vec3(0.0, 0.0, 1.0), glm::vec3(0.0, -1.0, 0.0)));
        ShadowTransforms.push_back(ShadowProjection * glm::lookAt(LightPosTmp, LightPosTmp + glm::vec3(0.0, 0.0, -1.0), glm::vec3(0.0, -1.0, 0.0)));
        
        glViewport(0, 0, ShadowWIDTH, ShadowHEIGHT);

        glBindFramebuffer(GL_FRAMEBUFFER, DepthMapFBO);

        ShadowGenShader.use();
        
        glClear(GL_DEPTH_BUFFER_BIT);

        for (int i = 0; i < 6; i++) {
            ShadowGenShader.setMat4("ShadowMatrices[" + std::to_string(i) + "]", ShadowTransforms[i]);
        }
        ShadowGenShader.setFloat("FarPlane", zFar);
        ShadowGenShader.setVec3("LightPosTmp", LightPosTmp);

        gBufferHandler.fetchVBO()->bind();

        glDrawArrays(GL_TRIANGLES, 0, gBufferHandler.fetchVBO()->size / sizeof(VertexData));

        glViewport(0, 0, WIDTH, HEIGHT);

        glBindFramebuffer(GL_FRAMEBUFFER, ShadowRenderFBO);

        glClear(GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT);

        ShadowRendererShader.use();

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, DepthCubemap);
        ShadowRendererShader.setInt("DepthMap", 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, gPosition);
        ShadowRendererShader.setInt("gPosition", 1);

        ShadowRendererShader.setVec3("lightPos", LightPosTmp);

        ShadowRendererShader.setVec3("viewPos", CameraMain.position);

        ShadowRendererShader.setFloat("FarPlane", zFar);

        BufferQuad.bind();

        glDrawArrays(GL_TRIANGLES, 0, 6);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        //Pass 3

        startRaytrace = glfwGetTime();

        RaytraceShader.bind();

        glBindImageTexture(0, RaytraceCurrColour, 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA32F);

        RaytraceShader.setInt("Width", WIDTH);
        RaytraceShader.setInt("Height", HEIGHT);
        RaytraceShader.setFloat("glfwTime", CurrentFrame);
        RaytraceShader.setInt("MSAAsamples", 1);
        RaytraceShader.setInt("MaximumDepth", 4);
        RaytraceShader.setInt("FrameIndex", FrameIndex);
        RaytraceShader.setVec3("CameraPos", CameraMain.position);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gPosition);
        RaytraceShader.setInt("gPosition", 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, gNormal);
        RaytraceShader.setInt("gNormal", 1);

        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, gAlbedo);
        RaytraceShader.setInt("gAlbedo", 2);

        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, gRoughness);
        RaytraceShader.setInt("gRoughness", 3);

        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, gIsDielectric);
        RaytraceShader.setInt("gIsDielectric", 4);

        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, gIOR);
        RaytraceShader.setInt("gIOR", 5);

        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, gIsEmissor);
        RaytraceShader.setInt("gIsEmissor", 6);

        RaytraceShader.setInt("MeshTextures", 7);
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D_ARRAY, model.GetTextureArrayID());

        //cout << "(" << CameraMain.position.x << ", " << CameraMain.position.y << ", " << CameraMain.position.z << ")\n";

        RaytraceShader.use((WIDTH + 15) / 16, (HEIGHT + 15) / 16, 1, GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);

        endRaytrace = glfwGetTime();

        //Pass 4

        glBindFramebuffer(GL_FRAMEBUFFER, AccumFBO);
        glClearColor(0.0, 0.0, 0.0, 1.0);
        glClear(GL_COLOR_BUFFER_BIT);  

        AccumShader.use();

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, RasterOutput);
        AccumShader.setInt("Raster", 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, RaytraceCurrColour);
        AccumShader.setInt("Raytrace", 1);

        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, ShadowRenderTexture);
        AccumShader.setInt("Shadow", 2);

        AccumShader.setInt("OutputType", static_cast<int>(OutputType));

        BufferQuad.bind();

        glDrawArrays(GL_TRIANGLES, 0, 6);

        //Pass 4.5

        MomentsShader.bind();
        
        glBindImageTexture(0, AccumulatedFirstMoment, 0, GL_FALSE, 0, GL_READ_WRITE, GL_R32F);
        glBindImageTexture(1, AccumulatedSecondMoment, 0, GL_FALSE, 0, GL_READ_WRITE, GL_R32F);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, RaytraceCurrColour);
        MomentsShader.setInt("IntegratedColour", 0);

        MomentsShader.setInt("FrameIndex", FrameIndex);

        MomentsShader.use((WIDTH + 15) / 16, (HEIGHT + 15) / 16, 1, GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);

        //Pass 5

        //Prepass (Pass < 0)

        startDenoise = glfwGetTime();

        SVGFShader.bind();

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gDepth);
        SVGFShader.setInt("gDepth", 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, gNormal);
        SVGFShader.setInt("gNormal", 1);

        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, gMotion);
        SVGFShader.setInt("gMotion", 2);

        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, DisplayOutput);
        SVGFShader.setInt("InputColour", 3);
        
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, AccumulatedFirstMoment);
        SVGFShader.setInt("AccumulatedFirstMoment", 4);

        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, AccumulatedSecondMoment);
        SVGFShader.setInt("AccumulatedSecondMoment", 5);

        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, prevDepth);
        SVGFShader.setInt("prevDepth", 6);

        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D, prevNormal);
        SVGFShader.setInt("prevNormal", 7);

        SVGFShader.setInt("FrameIndex", FrameIndex);

        SVGFShader.setInt("Width", WIDTH);
        SVGFShader.setInt("Height", HEIGHT);

        glActiveTexture(GL_TEXTURE8);
        glBindTexture(GL_TEXTURE_2D, IntegratedColour);
        SVGFShader.setInt("priorColourHistory", 8);

        SVGFShader.setInt("Iterations", -1);

        SVGFShader.setInt("TempAccType", TempAccType);

        glBindImageTexture(0, IntegratedColour, 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA32F);

        SVGFShader.use((WIDTH + 15) / 16, (HEIGHT + 15) / 16, 1, GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);
        
        // Main passes

        GLuint InputAtrous(IntegratedColour), OutputAtrous(AtrousB);
        GLuint InputVariance(0), OutputVariance(VarianceB);

        SVGFShader.bind();

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gDepth);
        SVGFShader.setInt("gDepth", 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, gNormal);
        SVGFShader.setInt("gNormal", 1);

        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, gMotion);
        SVGFShader.setInt("gMotion", 2);

        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, AccumulatedFirstMoment);
        SVGFShader.setInt("AccumulatedFirstMoment", 4);

        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, AccumulatedSecondMoment);
        SVGFShader.setInt("AccumulatedSecondMoment", 5);

        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, prevDepth);
        SVGFShader.setInt("prevDepth", 6);

        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D, prevNormal);
        SVGFShader.setInt("prevNormal", 7);

        SVGFShader.setInt("FrameIndex", FrameIndex);

        SVGFShader.setInt("Width", WIDTH);
        SVGFShader.setInt("Height", HEIGHT);

        for (int iteration = 0; iteration < iterationNum; iteration++) {

            SVGFShader.setInt("Iterations", iteration);

            glBindImageTexture(0, OutputAtrous, 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA32F);
            glBindImageTexture(1, OutputVariance, 0, GL_FALSE, 0, GL_READ_WRITE, GL_R32F);

            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, InputAtrous);
            SVGFShader.setInt("InputColour", 3);

            glActiveTexture(GL_TEXTURE8);
            glBindTexture(GL_TEXTURE_2D, InputVariance);
            SVGFShader.setInt("prevIterationVariance", 8);

            SVGFShader.use((WIDTH + 15) / 16, (HEIGHT + 15) / 16, 1, GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);

            InputAtrous = OutputAtrous;
            OutputAtrous = (OutputAtrous == AtrousA)? AtrousB : AtrousA;

            InputVariance = OutputVariance;
            OutputVariance = (OutputVariance == VarianceA)? VarianceB : VarianceA;
        }

        endDenoise = glfwGetTime();

        //Final pass

        glViewport(0, 0, WinWIDTH, WinHEIGHT);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(0.0, 0.0, 0.0, 1.0);
        glClear(GL_COLOR_BUFFER_BIT);

        OutputShader.use();

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, InputAtrous);
        OutputShader.setInt("DisplayOutput", 0);

        BufferQuad.bind();

        glDrawArrays(GL_TRIANGLES, 0, 6);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Options");

        if (ImGui::CollapsingHeader("GPU timing info")) {

            ImGui::Text("Times (in ms)");

            deltaGBuffer = endGBuffer - startGBuffer;
            deltaRaster = endRaster - startRaster;
            deltaRaytrace = endRaytrace - startRaytrace;
            deltaDenoise = endDenoise - startDenoise;
            {
                stringstream text;
                text << "G buffer" << ": " << deltaGBuffer * 1000.0;
                ImGui::Text(text.str().c_str());

                text.str("");
                text.clear();

                text << "Rasterizer" << ": " << deltaRaster * 1000.0;
                ImGui::Text(text.str().c_str());

                text.str("");
                text.clear();

                text << "Raytracer" << ": " << deltaRaytrace * 1000.0;
                ImGui::Text(text.str().c_str());

                text.str("");
                text.clear();

                text << "Denoiser" << ": " << deltaDenoise * 1000.0;
                ImGui::Text(text.str().c_str());
            }
        }

        if (ImGui::CollapsingHeader("Camera Data")) {
            ImGui::DragFloat3("Position", &CameraMain.position.x, 0.03f);
            ImGui::DragFloat3("Front", &CameraMain.front.x, 0.03f);
            ImGui::DragFloat3("Right", &CameraMain.right.x, 0.03f);
            ImGui::DragFloat3("Up", &CameraMain.up.x, 0.03f);
        }
        if (ImGui::CollapsingHeader("SVGF Options")) {
            ImGui::SliderInt("Iteration Amount", &iterationNum, 0, 5);
            if (ImGui::Combo("Temporal Accumulation Type", &TempAccType, "Exponential Moving Average\0Progressive\0")) FrameIndex = 0;
            if (ImGui::DragFloat("Shift size", &ShiftSize, 0.001f)) FrameIndex = 0;
        }
        if (ImGui::Button("Render frame as PNG")) {
            glBindTexture(GL_TEXTURE_2D, InputAtrous);

            GLfloat *pixels = new GLfloat[WIDTH * HEIGHT * 4];
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, pixels);

            vector<unsigned char> ImageData;
            ImageData.resize(WIDTH * HEIGHT * 4); 

            for (int x = 0; x < WIDTH; x++) {
                for (int y = 0; y < HEIGHT; y++) {
                    ImageData[(x + ((HEIGHT - 1) - y) * WIDTH) * 4 + 0] = clamp(int(round(pixels[(x + y * WIDTH) * 4 + 0] * 255.0)), 0, 255);
                    ImageData[(x + ((HEIGHT - 1) - y) * WIDTH) * 4 + 1] = clamp(int(round(pixels[(x + y * WIDTH) * 4 + 1] * 255.0)), 0, 255);
                    ImageData[(x + ((HEIGHT - 1) - y) * WIDTH) * 4 + 2] = clamp(int(round(pixels[(x + y * WIDTH) * 4 + 2] * 255.0)), 0, 255);
                    ImageData[(x + ((HEIGHT - 1) - y) * WIDTH) * 4 + 3] = clamp(int(round(pixels[(x + y * WIDTH) * 4 + 3] * 255.0)), 0, 255);
                }
            }
            stringstream FileName;
            {
                int index = 1;
                do {
                    FileName.str("");
                    FileName.clear();
                    FileName << "screenshots/image-" << index << ".png";
                    filesystem::path p{FileName.str()};
                    if (!filesystem::exists(p)) break;
                    index++;
                } while (index < 10000);
            }
            unsigned error = lodepng::encode(FileName.str(), ImageData, WIDTH, HEIGHT);

            if (error) {
                cout << "Error in file " << FileName.str() << " encoding: " << error << ", " << lodepng_error_text(error) << endl;
            }
        }
        ImGui::End();

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
        
        FPSCounter++;

        //_sleep(100);
    }
    glDeleteTextures(1, &RaytraceCurrColour);
    glDeleteTextures(1, &gAlbedo);
    glfwTerminate();
    return 0;
}