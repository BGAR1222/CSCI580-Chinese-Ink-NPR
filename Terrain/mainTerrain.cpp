/*
  Using start code from Terrain homework to initate the scence, but we delete terrain related functions.
  Credits:
  CSCI 580 Computer Graphics, Computer Science, USC
  Procedural Generation Assignment Starter Code
  Carter Slocum, PhD. + origional pipeline code by Jernej Barbic, PhD.

  Used works:
  - initScene(): called once at the beginning of the program, to initialize the scene
	you need to implement the procedural terrain mesh generation and call the noise texture generation in this function.
  - displayFunc(): called every time the scene needs to be rendered.
    If any per-frame information needs to be updated (passing camera position to the shader), here is the best place.
*/

#include "openGLHeader.h"
#include "glutHeader.h"
#include "openGLMatrix.h"
#include "imageIO.h"
#include "pipelineProgram.h"
#include "vbo.h"
#include "vao.h"
#include "Texture.h"
#include "PaperTexture.h"
#include "ObjLoader.h"
#include "RenderTarget.h"
#include "ContourLine.h"

#include <iostream>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <glm/glm.hpp>
#include <memory>
#include <sstream>
#include <iomanip>
#include <string>

#if defined(WIN32) || defined(_WIN32)
  #ifdef _DEBUG
    #pragma comment(lib, "glew32d.lib")
  #else
    #pragma comment(lib, "glew32.lib")
  #endif
#endif

#if defined(WIN32) || defined(_WIN32)
  char shaderBasePath[1024] = "../openGLHelper";
#else
  char shaderBasePath[1024] = "../openGLHelper";
#endif

using namespace std;

class GBufferProgram : public PipelineProgram
{
protected:
    int PreLink() override
    {
        glBindFragDataLocation(programHandle, 0, "gBuffer");
        glBindFragDataLocation(programHandle, 1, "toneNoise");
        return 0;
    }
};

int mousePos[2]; // x,y screen coordinates of the current mouse position

int leftMouseButton = 0; // 1 if pressed, 0 if not 
int middleMouseButton = 0; // 1 if pressed, 0 if not
int rightMouseButton = 0; // 1 if pressed, 0 if not

typedef enum { ROTATE, TRANSLATE, SCALE } CONTROL_STATE;
CONTROL_STATE controlState = ROTATE;

// Transformations of the terrain.
float terrainRotate[3] = { 0.0f, 0.0f, 0.0f }; 
// terrainRotate[0] gives the rotation around x-axis (in degrees)
// terrainRotate[1] gives the rotation around y-axis (in degrees)
// terrainRotate[2] gives the rotation around z-axis (in degrees)
float terrainTranslate[3] = { 0.0f, 0.0f, 0.0f };
float terrainScale[3] = { 1.0f, 1.0f, 1.0f };

// Width and height of the OpenGL window, in pixels.
int windowWidth = 1280;
int windowHeight = 720;
char windowTitle[512] = "CSCI580 Chinese Ink NPR";

int numVertices;

// Graphics helper classes.
OpenGLMatrix matrix;
PipelineProgram * pipelineProgram = nullptr;
PipelineProgram * gBufferProgram = nullptr;
PipelineProgram * screenEdgeProgram = nullptr;
std::unique_ptr<PipelineProgram> inkDiffusionProgram;

VBO * vboVertices = nullptr;
std::unique_ptr<VBO> vboNormals;
std::unique_ptr<VBO> vboModelUVs;

VAO * vao = nullptr;
VAO * gBufferVao = nullptr;
VAO * screenEdgeVao = nullptr;

// method A contour

std::unique_ptr<PipelineProgram> contourProgram;
std::unique_ptr<VAO> contourVao;
std::unique_ptr<VBO> contourVbo;
std::unique_ptr<VBO> contourStyleVbo;

ContourLineMesh contourMesh;

// paper Texture
std::unique_ptr<Texture> paperTexture;
std::unique_ptr<Texture> inkWashTexture;
std::unique_ptr<RenderTarget> gBufferTarget;
std::unique_ptr<RenderTarget> methodBInkTargets[2];

bool showGBufferDebug = false;
bool paperEffects = true;
bool viewingObj = false;

int methodAChangeView = 0;
// 0 = Method A, 1 = Method B
int activeRenderMethod = 0;

// screenEdgeFragment.glsl debug modes:
// 0 = final/combined edge
// 1 = normal buffer
// 2 = depth buffer
// 3 = object mask
// 4 = mask edge
// 5 = depth edge
// 6 = normal edge
// 7 = combined edge
int methodBDebugView = 0;

float methodAPaperStrength = 1.0f;
float methodABrushStrength = 0.35f;
float methodADiffusionStrength = 0.5f;
bool methodAFreehand = true;
bool methodAPaperGrayMapping = false;

float methodBDepthThreshold = 0.02f;
float methodBNormalThreshold = 0.15f;
float methodBDepthDisplayScale = 20.0f;
constexpr float defaultMethodBDiffusionStrength = 0.8f;
constexpr int defaultMethodBSpreadSteps = 3;
constexpr int methodBBoundarySteps = 3;
float methodBDiffusionStrength = defaultMethodBDiffusionStrength;
int methodBSpreadSteps = defaultMethodBSpreadSteps;
bool methodBDiffusionEnabled = true;
bool methodBBandingEnabled = true;
bool methodBFreehand = true;

constexpr float maxMethodALineWidth = 6.0f;
float methodALineWidth = 2.0f;
int methodBEdgeThickness = 1;

bool showParameterHUD = true;


/* The Following are funcitons for GLUT to handle events like window resizing and mouse input 
  You can leave these as they are*/

// Write a screenshot to the specified filename.
void saveScreenshot(const char * filename)
{
  unsigned char * screenshotData = new unsigned char[windowWidth * windowHeight * 3];
  glReadPixels(0, 0, windowWidth, windowHeight, GL_RGB, GL_UNSIGNED_BYTE, screenshotData);

  ImageIO screenshotImg(windowWidth, windowHeight, 3, screenshotData);

  if (screenshotImg.save(filename, ImageIO::FORMAT_JPEG) == ImageIO::OK)
    cout << "File " << filename << " saved successfully." << endl;
  else cout << "Failed to save file " << filename << '.' << endl;

  delete [] screenshotData;
}

// GLUT idle callback function.
void idleFunc()
{
  // Do some stuff... 
  // For example, here, you can save the screenshots to disk (to make the animation).
  // Notify GLUT that it should call displayFunc.
  glutPostRedisplay();
}

//handle window resizing
void reshapeFunc(int w, int h)
{
  w = w > 0 ? w : 1;
  h = h > 0 ? h : 1;
  windowWidth = w;
  windowHeight = h;
  glViewport(0, 0, w, h);

  if (gBufferTarget)
  {
    gBufferTarget->Resize(w, h);
  }
  for (auto& target : methodBInkTargets)
  {
    if (target)
      target->Resize(w, h);
  }

  // When the window has been resized, we need to re-set our projection matrix.
  matrix.SetMatrixMode(OpenGLMatrix::Projection);
  matrix.LoadIdentity();
  // You need to be careful about setting the zNear and zFar. 
  // Anything closer than zNear, or further than zFar, will be culled.
  const float zNear = 0.1f;
  const float zFar = 10000.0f;
  const float humanFieldOfView = 60.0f;
  matrix.Perspective(humanFieldOfView, 1.0f * w / h, zNear, zFar);
}

void mouseMotionDragFunc(int x, int y)
{
  // Mouse has moved, and one of the mouse buttons is pressed (dragging).

  // the change in mouse position since the last invocation of this function
  int mousePosDelta[2] = { x - mousePos[0], y - mousePos[1] };

  switch (controlState)
  {
    // translate the terrain
    case TRANSLATE:
      if (leftMouseButton)
      {
        // control x,y translation via the left mouse button
        terrainTranslate[0] += mousePosDelta[0] * 0.01f;
        terrainTranslate[1] -= mousePosDelta[1] * 0.01f;
      }
      if (middleMouseButton)
      {
        // control z translation via the middle mouse button
        terrainTranslate[2] += mousePosDelta[1] * 0.01f;
      }
      break;

    // rotate the terrain
    case ROTATE:
      if (leftMouseButton)
      {
        // control x,y rotation via the left mouse button
        terrainRotate[0] += mousePosDelta[1];
        terrainRotate[1] += mousePosDelta[0];
      }
      if (middleMouseButton)
      {
        // control z rotation via the middle mouse button
        terrainRotate[2] += mousePosDelta[1];
      }
      break;

    // scale the terrain
    case SCALE:
      if (leftMouseButton)
      {
        // control x,y scaling via the left mouse button
        terrainScale[0] *= 1.0f + mousePosDelta[0] * 0.01f;
        terrainScale[1] *= 1.0f - mousePosDelta[1] * 0.01f;
      }
      if (middleMouseButton)
      {
        // control z scaling via the middle mouse button
        terrainScale[2] *= 1.0f - mousePosDelta[1] * 0.01f;
      }
      break;
  }

  // store the new mouse position
  mousePos[0] = x;
  mousePos[1] = y;
}

void mouseMotionFunc(int x, int y)
{
  // Mouse has moved.
  // Store the new mouse position.
  mousePos[0] = x;
  mousePos[1] = y;
}

void mouseButtonFunc(int button, int state, int x, int y)
{
  // A mouse button has has been pressed or depressed.

  // Keep track of the mouse button state, in leftMouseButton, middleMouseButton, rightMouseButton variables.
  switch (button)
  {
    case GLUT_LEFT_BUTTON:
      leftMouseButton = (state == GLUT_DOWN);
    break;

    case GLUT_MIDDLE_BUTTON:
      middleMouseButton = (state == GLUT_DOWN);
    break;

    case GLUT_RIGHT_BUTTON:
      rightMouseButton = (state == GLUT_DOWN);
    break;
  }

  // Keep track of whether CTRL and SHIFT keys are pressed.
  switch (glutGetModifiers())
  {
    case GLUT_ACTIVE_CTRL:
      controlState = TRANSLATE;
    break;

    case GLUT_ACTIVE_SHIFT:
      controlState = SCALE;
    break;

    // If CTRL and SHIFT are not pressed, we are in rotate mode.
    default:
      controlState = ROTATE;
    break;
  }

  // Store the new mouse position.
  mousePos[0] = x;
  mousePos[1] = y;
}

void keyboardFunc(unsigned char key, int x, int y)
{
  switch (key)
  {
    case 27: // ESC key
      exit(0); // exit the program
    break;

    case ' ':
      cout << "You pressed the spacebar." << endl;
    break;

    case 'x':
      // Take a screenshot.
      saveScreenshot("screenshot.jpg");
    break;

    case 'P':
    case 'p':
      paperEffects = !paperEffects;
      cout << "Paper effects: " << (paperEffects ? "on" : "off") << endl;
    break;

    case 'g':
    case 'G':
      showGBufferDebug = !showGBufferDebug;

      cout
        << "G-buffer normal preview: "
        << (showGBufferDebug ? "on" : "off")
        << endl;
    break;

    case 'a':
    case 'A':
      activeRenderMethod = 0;
      methodAChangeView = 0;
      showGBufferDebug = false;
      cout << "Rendering Method A: Li-inspired ink rendering" << endl;
    break;

    case 'b':
    case 'B':
      activeRenderMethod = 1;
      methodBDebugView = 0;
      showGBufferDebug = false;
      cout << "Rendering Method B: screen-space ink rendering" << endl;
    break;

    case '0':
      activeRenderMethod = 0;
      methodAChangeView = 0;
      showGBufferDebug = false;
      cout << "Method A: Final" << endl;
    break;

    case '1':
      activeRenderMethod = 0;
      methodAChangeView = 1;
      showGBufferDebug = false;
      cout << "Method A: Interior Ink" << endl;
    break;

    case '2':
      activeRenderMethod = 0;
      methodAChangeView = 2;
      showGBufferDebug = false;
      cout << "Method A: Contour Lines" << endl;
    break;

    case '3':
      activeRenderMethod = 0;
      methodAChangeView = 3;
      showGBufferDebug = false;
      cout << "Method A: Combined Ink" << endl;
    break;

    case '4':
      activeRenderMethod = 1;
      methodBDebugView = 3;
      showGBufferDebug = false;
      cout << "Method B: Object Mask" << endl;
    break;

    case '5':
      activeRenderMethod = 1;
      methodBDebugView = 4;
      showGBufferDebug = false;
      cout << "Method B: Mask Edge" << endl;
    break;

    case '6':
      activeRenderMethod = 1;
      methodBDebugView = 5;
      showGBufferDebug = false;
      cout << "Method B: Depth Edge" << endl;
    break;

    case '7':
      activeRenderMethod = 1;
      methodBDebugView = 6;
      showGBufferDebug = false;
      cout << "Method B: Normal Edge" << endl;
    break;

    case '8':
      activeRenderMethod = 1;
      methodBDebugView = 7;
      showGBufferDebug = false;
      cout << "Method B: Combined Edge" << endl;
    break;

    case '9':
      activeRenderMethod = 1;
      methodBDebugView = 1;
      showGBufferDebug = false;
      cout << "Method B: Normal Buffer" << endl;
    break;

    case 'd':
    case 'D':
      activeRenderMethod = 1;
      methodBDebugView = 2;
      showGBufferDebug = false;
      cout << "Method B: Depth Buffer" << endl;
    break;

    // GUI
    //Depth Threshold

    //Paper Strength
    case 't':
    case 'T':
        methodAPaperStrength = std::max(
            0.0f, methodAPaperStrength - 0.1f
        );
        break;

    case 'y':
    case 'Y':
        methodAPaperStrength = std::min(
            2.0f, methodAPaperStrength + 0.1f
        );
        break;

    //Brush Strength
    case 'u':
    case 'U':
        methodABrushStrength = std::max(
            0.0f, methodABrushStrength - 0.05f
        );
        break;

    case 'i':
    case 'I':
        methodABrushStrength = std::min(
            1.0f, methodABrushStrength + 0.05f
        );
        break;

    case 'o':
    case 'O':
    case 'k':
    case 'K':
    {
        float& strength = activeRenderMethod == 0
            ? methodADiffusionStrength : methodBDiffusionStrength;
        float step = (key == 'k' || key == 'K') ? 0.05f : -0.05f;
        strength = std::max(0.0f, std::min(1.0f, strength + step));
        break;
    }

    case 'v':
    case 'V':
        if (activeRenderMethod == 1)
            methodBDiffusionEnabled = !methodBDiffusionEnabled;
        break;

    case 'l':
    case 'L':
        if (activeRenderMethod == 0)
            methodAFreehand = !methodAFreehand;
        else
            methodBFreehand = !methodBFreehand;
        break;

    case 'j':
    case 'J':
        if (activeRenderMethod == 0)
            methodAPaperGrayMapping = !methodAPaperGrayMapping;
        break;

    case 'm':
    case 'M':
        if (activeRenderMethod == 1)
            methodBBandingEnabled = !methodBBandingEnabled;
        break;

    case '-':
        if (activeRenderMethod == 1)
            methodBSpreadSteps = std::max(1, methodBSpreadSteps - 1);
        break;

    case '=':
    case '+':
        if (activeRenderMethod == 1)
            methodBSpreadSteps = std::min(6, methodBSpreadSteps + 1);
        break;

    case 'q':
    case 'Q':
        methodBDepthThreshold = std::max(
            0.001f,
            methodBDepthThreshold - 0.005f
        );
        cout << "Depth Threshold: "
             << methodBDepthThreshold << endl;
        break;

    case 'w':
    case 'W':
        methodBDepthThreshold = std::min(
            0.1f,
            methodBDepthThreshold + 0.005f
        );
        cout << "Depth Threshold: "
             << methodBDepthThreshold << endl;
        break;
    
    //Normal threshold
    case 'e':
    case 'E':
        methodBNormalThreshold = std::max(
            0.01f,
            methodBNormalThreshold - 0.01f
        );
        cout << "Normal Threshold: "
             << methodBNormalThreshold << endl;
        break;

    // Increase Normal Threshold
    case 'r':
    case 'R':
        methodBNormalThreshold = std::min(
            0.5f,
            methodBNormalThreshold + 0.01f
        );
        cout << "Normal Threshold: "
             << methodBNormalThreshold << endl;
        break;

    //HUD
    case 'h':
    case 'H':
        showParameterHUD = !showParameterHUD;
        break;

    // Reset parameters
    case 'z':
    case 'Z':
        if (activeRenderMethod == 0){
          methodAPaperStrength = 1.0f;
          methodABrushStrength = 0.35f;
          methodADiffusionStrength = 0.5f;
          methodALineWidth = 1.0f;
          methodAFreehand = true;
          methodAPaperGrayMapping = false;
      }
      else{
          methodBDepthThreshold = 0.02f;
          methodBNormalThreshold = 0.15f;
          methodBEdgeThickness = 1;
          methodBDiffusionStrength = defaultMethodBDiffusionStrength;
          methodBSpreadSteps = defaultMethodBSpreadSteps;
          methodBDiffusionEnabled = true;
          methodBBandingEnabled = true;
          methodBFreehand = true;
      }

      cout << "Parameters reset." << endl;
      break;

    case '[':
      if (activeRenderMethod == 0)
      {
          methodALineWidth = std::max(
              0.1f,
              methodALineWidth - 0.1f
          );
      }
      else
      {
          methodBEdgeThickness = std::max(
              1,
              methodBEdgeThickness - 1
          );
      }
      break;

    case ']':
      if (activeRenderMethod == 0)
      {
          methodALineWidth = std::min(
              maxMethodALineWidth,
              methodALineWidth + 0.1f
          );
      }
      else
      {
          methodBEdgeThickness = std::min(
            4,
              methodBEdgeThickness + 1
          );
      }
       break;
  }
}

void renderGBufferPass(
  float modelViewMatrix[16],
  float projectionMatrix[16])
{
  gBufferTarget->BindForWriting();

  // Background depth must remain zero so the screen-space
  // shader can construct an object mask.
  glClearColor(
      0.0f,
      0.0f,
      0.0f,
      0.0f
  );

  glClear(
      GL_COLOR_BUFFER_BIT |
      GL_DEPTH_BUFFER_BIT
  );

  glEnable(GL_DEPTH_TEST);

  gBufferProgram->Bind();

  gBufferProgram->SetUniformVariableMatrix4fv(
      "modelViewMatrix",
      GL_FALSE,
      modelViewMatrix
  );

  gBufferProgram->SetUniformVariableMatrix4fv(
      "projectionMatrix",
      GL_FALSE,
      projectionMatrix
  );

  inkWashTexture->Bind(GL_TEXTURE3);

  gBufferVao->Bind();

  glDrawArrays(
      GL_TRIANGLES,
      0,
      numVertices
  );
}

void renderMethodBScreenPass()
{
  if (methodBDebugView == 0)
    methodBInkTargets[0]->BindForWriting();
  else
    RenderTarget::BindDefault();

  // The full-screen triangle must not be rejected by geometry depth.
  glDisable(GL_DEPTH_TEST);

  screenEdgeProgram->Bind();

  gBufferTarget->BindColorTexture(GL_TEXTURE2);
  gBufferTarget->BindToneNoiseTexture(GL_TEXTURE3);

  glUniform2f(
      screenEdgeProgram->GetUniformVariableHandle(
          "texelSize"
      ),
      1.0f / static_cast<float>(gBufferTarget->GetWidth()),
      1.0f / static_cast<float>(gBufferTarget->GetHeight())
  );

  screenEdgeProgram->SetUniformVariablei(
      "debugView",
      methodBDebugView
  );

  screenEdgeProgram->SetUniformVariablef(
      "depthThreshold",
      methodBDepthThreshold
  );

  screenEdgeProgram->SetUniformVariablef(
      "normalThreshold",
      methodBNormalThreshold
  );

  screenEdgeProgram->SetUniformVariablei(
      "edgeThickness",
      methodBEdgeThickness
  );

  screenEdgeProgram->SetUniformVariablef(
      "depthDisplayScale",
      methodBDepthDisplayScale
  );
  screenEdgeProgram->SetUniformVariablei("bandingEnabled", methodBBandingEnabled);
  screenEdgeProgram->SetUniformVariablei("freehandEdges", methodBFreehand);

  screenEdgeVao->Bind();

  // fullScreenVertex.glsl creates the triangle from gl_VertexID.
  glDrawArrays(
      GL_TRIANGLES,
      0,
      3
  );

}

void renderMethodBInkComposite()
{
  enum Stage { MainSpread, BoundaryAbsorption, Composite };
  const float strength = methodBDiffusionEnabled ? methodBDiffusionStrength : 0.0f;

  inkDiffusionProgram->Bind();
  paperTexture->Bind(GL_TEXTURE1);
  screenEdgeVao->Bind();

  // Each pass reads the previous density texture and writes to the other.
  int source = 0;
  if (strength > 0.0f)
  {
    const int steps = methodBSpreadSteps + methodBBoundarySteps;
    for (int step = 0; step < steps; ++step)
    {
      const int destination = 1 - source;
      methodBInkTargets[destination]->BindForWriting();
      methodBInkTargets[source]->BindColorTexture(GL_TEXTURE2);
      const Stage stage = step < methodBSpreadSteps ? MainSpread : BoundaryAbsorption;
      inkDiffusionProgram->SetUniformVariablei("stage", stage);
      glDrawArrays(GL_TRIANGLES, 0, 3);
      source = destination;
    }
  }

  RenderTarget::BindDefault();
  methodBInkTargets[source]->BindColorTexture(GL_TEXTURE2);
  inkDiffusionProgram->SetUniformVariablei("stage", Composite);
  inkDiffusionProgram->SetUniformVariablef("diffusionStrength", strength);
  inkDiffusionProgram->SetUniformVariablef("paperStrength", paperEffects ? 1.0f : 0.0f);
  glDrawArrays(GL_TRIANGLES, 0, 3);
}

// new contour

void drawContourLines(
    float* modelViewMatrix,
    float* projectionMatrix)
{
    // Skip terrain and the interior-only preview
    if (!viewingObj || methodAChangeView == 1)
        return;

    // Convert the existing matrix array into a GLM matrix.
    glm::mat4 transform(1.0f);

    for (int column = 0; column < 4; ++column){
        for (int row = 0; row < 4; ++row){
            transform[column][row] = modelViewMatrix[column * 4 + row];
        }
    }

    // Select valid (visible) contour edges using Equation (2)
    const auto lines =
        extractContourLineLines(contourMesh, transform);

    if (lines.empty()){
      return;
    }

    // Pack the endpoints into the float layout expected by the VBO
    std::vector<float> positions;
    std::vector<float> styles;
    positions.reserve(lines.size() * 3);
    styles.reserve(lines.size() * 2);

    for (const auto& vertex : lines)
    {
        const glm::vec3& p = vertex.position;
        positions.insert(positions.end(), {p.x, p.y, p.z});
        styles.insert(styles.end(), {vertex.bend, vertex.diffuse});
    }

    contourVbo->Bind();

    glBufferData(
        GL_ARRAY_BUFFER,
        positions.size() * sizeof(float),
        positions.data(),
        GL_DYNAMIC_DRAW
    );
    contourStyleVbo->Bind();
    glBufferData(GL_ARRAY_BUFFER, styles.size() * sizeof(float), styles.data(), GL_DYNAMIC_DRAW);

    contourProgram->Bind();

    contourProgram->SetUniformVariableMatrix4fv(
        "modelViewMatrix",
        GL_FALSE,
        modelViewMatrix
    );

    contourProgram->SetUniformVariableMatrix4fv(
        "projectionMatrix",
        GL_FALSE,
        projectionMatrix
    );

    glUniform2f(contourProgram->GetUniformVariableHandle("viewportSize"),
                static_cast<float>(windowWidth), static_cast<float>(windowHeight));
    contourProgram->SetUniformVariablef("lineWidth", methodALineWidth);
    contourProgram->SetUniformVariablei("freehand", methodAFreehand);
    contourProgram->SetUniformVariablei("changeView", methodAChangeView);

    contourVao->Bind();

    // Hide edges behind the model, while preserving the model depth
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glDrawArrays(
        GL_LINES,
        0,
        static_cast<GLsizei>(lines.size())
    );

    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
}

// Draw a line of text using GLUT bitmap fonts.
void drawHUDText(float x, float y, const std::string& text)
{
    glRasterPos2f(x, y);

    for (char c : text)
    {
        glutBitmapCharacter(
            GLUT_BITMAP_HELVETICA_18,
            static_cast<int>(static_cast<unsigned char>(c))
        );
    }
}

void renderParameterHUD()
{
    if (!showParameterHUD)
        return;

    glUseProgram(0);
    glDisable(GL_DEPTH_TEST);

    // Set up coordinates.
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, windowWidth, windowHeight, 0, -1, 1);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glColor3f(0.05f, 0.05f, 0.05f);

    std::ostringstream depthText;
    depthText << std::fixed << std::setprecision(3)
              << methodBDepthThreshold;

    std::ostringstream normalText;
    normalText << std::fixed << std::setprecision(3)
               << methodBNormalThreshold;
    std::ostringstream lineText;
    lineText << std::fixed << std::setprecision(2)
            << methodALineWidth << " / " << maxMethodALineWidth;

    drawHUDText(20, 25, "Chinese Ink NPR Parameters");

    drawHUDText(
        20, 50,
        activeRenderMethod == 0 ? "Method A" : "Method B"
    );

    if (activeRenderMethod == 0){
      std::ostringstream paperText;
      paperText << std::fixed << std::setprecision(2)
                << methodAPaperStrength;

      std::ostringstream brushText;
      brushText << std::fixed << std::setprecision(2)
                << methodABrushStrength;

      std::ostringstream diffusionText;
      diffusionText << std::fixed << std::setprecision(2)
                    << methodADiffusionStrength;

      drawHUDText(
          20, 75,
          "Paper Strength: " + paperText.str() + " [T/Y]"
      );

      drawHUDText(
          20, 95,
          "Brush Strength: " + brushText.str() + " [U/I]"
      );

      drawHUDText(
          20, 115,
          "Ink Wash Strength: " + diffusionText.str() + " [O/K]"
      );

      drawHUDText(
          20, 155,
          "Line Width: " + lineText.str() + " [ [ / ] ]"
      );

      drawHUDText(20, 135, paperEffects ?
          "Paper Effects: ON [P]" : "Paper Effects: OFF [P]");
      drawHUDText(20, 175, methodAPaperGrayMapping ? "Tones: Paper mapping [J]" : "Tones: Standard [J]");
      if (viewingObj)
          drawHUDText(20, 195, methodAFreehand ? "Contour: Freehand [L]" : "Contour: Uniform [L]");
  }
  else{
      drawHUDText(
          20, 75,
          "Depth Threshold: " + depthText.str() + " [Q/W]"
      );

      drawHUDText(
          20, 95,
          "Normal Threshold: " + normalText.str() + " [E/R]"
      );
      drawHUDText(
          20, 115,
          "Edge Thickness: " +
          std::to_string(methodBEdgeThickness) +
          " [ [ / ] ]"
      );
      std::ostringstream diffusionText;
      diffusionText << std::fixed << std::setprecision(2) << methodBDiffusionStrength;
      drawHUDText(20, 135,
          std::string("Ink Diffusion: ") + (methodBDiffusionEnabled ? "ON" : "OFF") +
          " [V]   Strength: " + diffusionText.str() + " [O/K]");
      drawHUDText(20, 155,
          "Main Spread: " + std::to_string(methodBSpreadSteps) + " px [-/+]");
      drawHUDText(20, 175, methodBBandingEnabled ? "Tone: Five bands [M]" : "Tone: Continuous [M]");
      drawHUDText(20, 195, methodBFreehand ? "Edges: Freehand [L]" : "Edges: Uniform [L]");
  }

  drawHUDText(20, 220, "[Z] Reset   [H] Hide HUD");

    // Restore matrices.
    glPopMatrix();

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();

    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
}

// This is the main display function. It is called automatically by GLUT
// if you are familiar with Unity, this is similar to the Update() function but for rendering.
void displayFunc()
{
    // Build the model-view matrix.
    matrix.SetMatrixMode(
        OpenGLMatrix::ModelView
    );

    matrix.LoadIdentity();

    const double modelCameraScale =
        (std::max)(
            1.0,
            static_cast<double>(windowHeight)
                / windowWidth
        );

    matrix.LookAt(
        0.0f,
        viewingObj
            ? static_cast<float>(
                2.5 * modelCameraScale
              )
            : 10.0f,
        viewingObj
            ? static_cast<float>(
                8.0 * modelCameraScale
              )
            : 5.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        1.0f,
        0.0f
    );

    matrix.Translate(
        terrainTranslate[0],
        terrainTranslate[1],
        terrainTranslate[2]
    );

    matrix.Rotate(
        terrainRotate[0],
        1.0f,
        0.0f,
        0.0f
    );

    matrix.Rotate(
        terrainRotate[1],
        0.0f,
        1.0f,
        0.0f
    );

    matrix.Rotate(
        terrainRotate[2],
        0.0f,
        0.0f,
        1.0f
    );

    matrix.Scale(
        terrainScale[0],
        terrainScale[1],
        terrainScale[2]
    );

    float modelViewMatrix[16];

    matrix.SetMatrixMode(
        OpenGLMatrix::ModelView
    );

    matrix.GetMatrix(
        modelViewMatrix
    );

    float projectionMatrix[16];

    matrix.SetMatrixMode(
        OpenGLMatrix::Projection
    );

    matrix.GetMatrix(
        projectionMatrix
    );

    // ---------------------------------------------------------
    // G-buffer debug path
    // ---------------------------------------------------------
    if (showGBufferDebug)
    {
      renderGBufferPass(modelViewMatrix,projectionMatrix);
        // Copy the G-buffer color texture to the screen.
        //
        // Its RGB channels contain encoded normals, so the
        // result appears as a normal visualization.
        glBindFramebuffer(
            GL_READ_FRAMEBUFFER,
            gBufferTarget->GetFramebuffer()
        );

        glReadBuffer(
            GL_COLOR_ATTACHMENT0
        );

        glBindFramebuffer(
            GL_DRAW_FRAMEBUFFER,
            0
        );

        glDrawBuffer(GL_BACK);

        glBlitFramebuffer(
            0,
            0,
            gBufferTarget->GetWidth(),
            gBufferTarget->GetHeight(),
            0,
            0,
            windowWidth,
            windowHeight,
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST
        );

        // Restore normal window rendering state.
        glBindFramebuffer(
            GL_FRAMEBUFFER,
            0
        );

        glViewport(
            0,
            0,
            windowWidth,
            windowHeight
        );

        glClearColor(
            0.92f,
            0.89f,
            0.80f,
            1.0f
        );

        glutSwapBuffers();
        return;
    }

    // ---------------------------------------------------------
    // Method B: G-buffer followed by screen-space edge rendering.
    // ---------------------------------------------------------
    if (activeRenderMethod == 1)
    {
        renderGBufferPass(
            modelViewMatrix,
            projectionMatrix
        );

        renderMethodBScreenPass();
        if (methodBDebugView == 0)
            renderMethodBInkComposite();
        glActiveTexture(GL_TEXTURE0);
        glEnable(GL_DEPTH_TEST);
        renderParameterHUD();

        glutSwapBuffers();
        return;
    }

    // ---------------------------------------------------------
    // Method A: paint the interior, then draw the visible contour.
    // ---------------------------------------------------------
    RenderTarget::BindDefault();
    glViewport(0, 0, windowWidth, windowHeight);
    glClearColor(0.92f, 0.89f, 0.80f, 1.0f);

    glClear(
        GL_COLOR_BUFFER_BIT |
        GL_DEPTH_BUFFER_BIT
    );

    glEnable(GL_DEPTH_TEST);

    pipelineProgram->Bind();

    // use new method A while doing Obj

    pipelineProgram
        ->SetUniformVariableMatrix4fv(
            "modelViewMatrix",
            GL_FALSE,
            modelViewMatrix
        );

    pipelineProgram
        ->SetUniformVariableMatrix4fv(
            "projectionMatrix",
            GL_FALSE,
            projectionMatrix
        );

    glUniform2f(pipelineProgram->GetUniformVariableHandle("viewportSize"),
                static_cast<float>(windowWidth), static_cast<float>(windowHeight));
    pipelineProgram->SetUniformVariablei("changeView", methodAChangeView);
    pipelineProgram->SetUniformVariablei("usePaperGrayMapping", methodAPaperGrayMapping);
    pipelineProgram->SetUniformVariablef("paperStrength", paperEffects ? methodAPaperStrength : 0.0f);
    pipelineProgram->SetUniformVariablef("brushStrength", paperEffects ? methodABrushStrength : 0.0f);
    pipelineProgram->SetUniformVariablef(
        "diffusionStrength",
        paperEffects ? methodADiffusionStrength : 0.0f
    );

    paperTexture->Bind(GL_TEXTURE1);
    inkWashTexture->Bind(GL_TEXTURE3);
    
    vao->Bind();

    // Slightly offset the model depth to reduce contour flickering.
    if (viewingObj)
    {
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.0f, 1.0f);
    }

    glDrawArrays(
        GL_TRIANGLES,
        0,
        numVertices
    );

    if (viewingObj){
      glDisable(GL_POLYGON_OFFSET_FILL);
    }

    // Draw the selected contour edges
    drawContourLines(modelViewMatrix, projectionMatrix);

    glActiveTexture(GL_TEXTURE0);
    renderParameterHUD();

    glutSwapBuffers();
}


void initObjGeometry(const ObjMesh& mesh)
{
  // The VBO helper stores buffer sizes in an int.
  const auto maxVertices = (std::numeric_limits<int>::max)() / (3 * sizeof(float));
  if (mesh.vertices.size() > maxVertices)
    throw std::runtime_error("OBJ is too large for the mesh buffer.");

  glm::dvec3 minimum(mesh.vertices.front().position);
  glm::dvec3 maximum = minimum;
  for (const ObjVertex& vertex : mesh.vertices)
  {
    minimum = glm::min(minimum, glm::dvec3(vertex.position));
    maximum = glm::max(maximum, glm::dvec3(vertex.position));
  }

  // Center the mesh and fit it inside the preview camera's view.
  const glm::dvec3 center = (minimum + maximum) * 0.5;
  const double scale = 7.0 / glm::length(maximum - minimum);
  std::vector<float> positions, normals, uvs;
  positions.reserve(mesh.vertices.size() * 3);
  normals.reserve(mesh.vertices.size() * 3);
  uvs.reserve(mesh.vertices.size() * 2);
  for (const ObjVertex& vertex : mesh.vertices)
  {
    const glm::vec3 p((glm::dvec3(vertex.position) - center) * scale);
    const glm::vec2 uv = vertex.hasUV ? vertex.uv : glm::vec2(p.x, p.z) / 7.0f + 0.5f;
    positions.insert(positions.end(), {p.x, p.y, p.z});
    normals.insert(normals.end(), {vertex.normal.x, vertex.normal.y, vertex.normal.z});
    uvs.insert(uvs.end(), {uv.x, uv.y});
  }

  // new contour line
  // Build shared-edge information from the centered/scaled model.
  contourMesh = buildContourLineMesh(positions, mesh.positionIndices);

  // Create the program used to draw contour lines.
  contourProgram.reset(new PipelineProgram());

  if (contourProgram->BuildShadersFromFiles(
          shaderBasePath,
          "contourLineVertex.glsl",
          "contourLineFragment.glsl",
          "contourLineGeometry.glsl") != 0)
  {
      throw std::runtime_error("Failed to build the contour line shaders.");
  }

  // Allocate an initial buffer. Its contents are replaced each frame.
  const float initialLine[6] = {0, 0, 0, 0, 0, 0};

  contourVbo.reset(
      new VBO(2, 3, initialLine, GL_DYNAMIC_DRAW)
  );
  const float initialStyle[4] = {0, 0, 0, 0};
  contourStyleVbo.reset(new VBO(2, 2, initialStyle, GL_DYNAMIC_DRAW));

  contourVao.reset(new VAO());

  contourVao->ConnectPipelineProgramAndVBOAndShaderVariable(
      contourProgram.get(),
      contourVbo.get(),
      "position"
  );
  contourVao->ConnectPipelineProgramAndVBOAndShaderVariable(
      contourProgram.get(), contourStyleVbo.get(), "strokeStyle");

  numVertices = static_cast<int>(mesh.vertices.size());
  vboVertices = new VBO(numVertices, 3, positions.data());
  vboNormals.reset(new VBO(numVertices, 3, normals.data()));
  vboModelUVs.reset(new VBO(numVertices, 2, uvs.data()));
  vao->ConnectPipelineProgramAndVBOAndShaderVariable(pipelineProgram, vboVertices, "position");
  vao->ConnectPipelineProgramAndVBOAndShaderVariable(pipelineProgram, vboNormals.get(), "normal");
  vao->ConnectPipelineProgramAndVBOAndShaderVariable(pipelineProgram, vboModelUVs.get(), "modelUV");

  gBufferVao->ConnectPipelineProgramAndVBOAndShaderVariable(gBufferProgram, vboVertices, "position");
  gBufferVao->ConnectPipelineProgramAndVBOAndShaderVariable(gBufferProgram, vboNormals.get(),"normal");
}

void initScene(const ObjMesh* model)
{
  // Match the window background to the paper color used by the ink shader.
  glClearColor(0.92f, 0.89f, 0.80f, 1.0f);

  // Enable z-buffering (i.e., hidden surface removal using the z-buffer algorithm).
  glEnable(GL_DEPTH_TEST);

  // Create a pipeline program. This operation must be performed BEFORE we initialize any VAOs.
  // A pipeline program contains our shaders. Different pipeline programs may contain different shaders.
  pipelineProgram = new PipelineProgram(); // Load and set up the pipeline program, including its shaders.
  // Load and set up the pipeline program, including its shaders.
  const char* vertexShader = "inkModelVertex.glsl";
  if (pipelineProgram->BuildShadersFromFiles(shaderBasePath, vertexShader, "inkCompositeFragment.glsl") != 0)
  {
    throw std::runtime_error("Failed to build the ink shaders.");
  } 
  gBufferProgram = new GBufferProgram();

  if (gBufferProgram->BuildShadersFromFiles(
        shaderBasePath,
        vertexShader,
        "gbufferFragment.glsl") != 0)
  {
    throw std::runtime_error(
        "Failed to build the G-buffer shaders."
    );
  }

cout << "Successfully built the G-buffer program." << endl;

  screenEdgeProgram = new PipelineProgram();

if (screenEdgeProgram->BuildShadersFromFiles(
      shaderBasePath,
      "fullScreenVertex.glsl",
      "screenEdgeFragment.glsl") != 0)
{
  throw std::runtime_error(
      "Failed to build the screen-space edge shaders."
  );
}

cout << "Successfully built the screen-space edge program." << endl;
cout << "Successfully built the pipeline program." << endl;

  inkDiffusionProgram.reset(new PipelineProgram());
  if (inkDiffusionProgram->BuildShadersFromFiles(
          shaderBasePath, "fullScreenVertex.glsl", "inkDiffusionFragment.glsl") != 0)
  {
    throw std::runtime_error("Failed to build the ink diffusion shaders.");
  }
  inkDiffusionProgram->Bind();
  inkDiffusionProgram->SetUniformVariablei("paperTexture", 1);
  inkDiffusionProgram->SetUniformVariablei("inkTexture", 2);
  inkDiffusionProgram->SetUniformVariablei("boundarySteps", methodBBoundarySteps);

  // Bind the pipeline program that we just created. 
  // The purpose of binding a pipeline program is to activate the shaders that it contains, i.e.,
  // any object rendered from that point on, will use those shaders.
  // When the application starts, no pipeline program is bound, which means that rendering is not set up.
  // So, at some point (such as below), we need to bind a pipeline program.
  // From that point on, exactly one pipeline program is bound at any moment of time.
  pipelineProgram->Bind();

  paperTexture = createPaperTexture(512, 580);
  inkWashTexture = createInkWashTexture(512, 582);
  paperTexture->Bind(GL_TEXTURE1);

  // Tell the ink shader which texture unit contains the paper texture.
  pipelineProgram->SetUniformVariablei("paperTexture", 1);
  pipelineProgram->SetUniformVariablei("inkWashTexture", 3);
  pipelineProgram->SetUniformVariablef("noiseScale", 1.0f);
  gBufferProgram->Bind();
  gBufferProgram->SetUniformVariablei("inkWashTexture", 3);

  // Restore texture unit 0 as the active unit before creating geometry.
  glActiveTexture(GL_TEXTURE0);

  vao = new VAO();
  gBufferVao = new VAO();
  screenEdgeVao = new VAO();

  screenEdgeProgram->Bind();

// G-buffer will be bound to texture unit 2.
// Unit 0 is already used by terrain noise.
// Unit 1 is already used by paper texture.
screenEdgeProgram->SetUniformVariablei(
    "gBufferTexture",
    2
);
screenEdgeProgram->SetUniformVariablei("toneNoiseTexture", 3);

screenEdgeProgram->SetUniformVariablef(
    "depthThreshold",
    methodBDepthThreshold
);
screenEdgeProgram->SetUniformVariablei(
    "edgeThickness",
    methodBEdgeThickness
);

screenEdgeProgram->SetUniformVariablef(
    "normalThreshold",
    methodBNormalThreshold
);

screenEdgeProgram->SetUniformVariablef(
    "depthDisplayScale",
    methodBDepthDisplayScale
);

// Restore Method A as the currently active program.
pipelineProgram->Bind();

  gBufferTarget.reset(new RenderTarget(windowWidth,windowHeight));
  for (auto& target : methodBInkTargets)
  {
    target.reset(new RenderTarget(windowWidth, windowHeight, RenderTarget::Kind::InkDensity));
  }

  cout << "G-buffer framebuffer created: "<< windowWidth << " x " << windowHeight << endl;

  initObjGeometry(*model);
  cout << "GL error status is: " << glGetError() << endl;
}


int main(int argc, char *argv[]){

  ObjMesh model;
  // ask for obj model (necessary)
  if (argc != 3 || argv[2][0] == '\0' || std::strcmp(argv[1], "--obj") != 0){
    cerr << "Need obj path: " << argv[0] << " [--obj <path-to-model.obj>]" << endl;
    return EXIT_FAILURE;
  }

  try{
    model = loadObj(argv[2], true);
    cout << "Loaded OBJ: " << argv[2] << " (" << model.vertices.size() / 3 << " triangles)" << endl;
  }
  catch (const std::exception& error){
    cerr << error.what() << endl;
    return EXIT_FAILURE;
  }
  viewingObj = true;
  // Keep application arguments out of GLUT's option parser.
  argc = 1;
  argv[1] = nullptr;

  cout << "Initializing GLUT..." << endl;
  glutInit(&argc,argv);

  cout << "Initializing OpenGL..." << endl;

  #ifdef __APPLE__
    glutInitDisplayMode(GLUT_3_2_CORE_PROFILE | GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH | GLUT_STENCIL);
  #else
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH | GLUT_STENCIL);
  #endif

  glutInitWindowSize(windowWidth, windowHeight);
  glutInitWindowPosition(0, 0);
  glutCreateWindow(windowTitle);

  cout << "OpenGL Version: " << glGetString(GL_VERSION) << endl;
  cout << "OpenGL Renderer: " << glGetString(GL_RENDERER) << endl;
  cout << "Shading Language Version: " << glGetString(GL_SHADING_LANGUAGE_VERSION) << endl;

  #ifdef __APPLE__
    // This is needed on recent Mac OS X versions to correctly display the window.
    glutReshapeWindow(windowWidth - 1, windowHeight - 1);
  #endif

  // Tells GLUT to use a particular display function to redraw.
  glutDisplayFunc(displayFunc);
  // Perform animation inside idleFunc.
  glutIdleFunc(idleFunc);
  // callback for mouse drags
  glutMotionFunc(mouseMotionDragFunc);
  // callback for idle mouse movement
  glutPassiveMotionFunc(mouseMotionFunc);
  // callback for mouse button changes
  glutMouseFunc(mouseButtonFunc);
  // callback for resizing the window
  glutReshapeFunc(reshapeFunc);
  // callback for pressing the keys on the keyboard
  glutKeyboardFunc(keyboardFunc);

  // init glew
  #ifdef __APPLE__
    // nothing is needed on Apple
  #else
    // Windows, Linux
    GLint result = glewInit();
    if (result != GLEW_OK)
    {
      cout << "error: " << glewGetErrorString(result) << endl;
      exit(EXIT_FAILURE);
    }
  #endif

  try
  {
    initScene(&model);
    model = ObjMesh{};
  }
  catch (const std::exception& error)
  {
    cerr << error.what() << endl;
    return EXIT_FAILURE;
  }

  // Sink forever into the GLUT loop.
  glutMainLoop();
}
