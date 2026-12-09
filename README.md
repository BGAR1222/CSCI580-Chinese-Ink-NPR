# CSCI 580 Chinses Ink NPR
Team Members: 
- Allan Tsai awtsai@usc.edu
- Nathan Liu liunatha@usc.edu
- Jiarui Peng jiaruipe@usc.edu
- Yinan Zhang yinanz56@usc.edu

## Overview (Proposal)
Our project aims to make a real-time non-photorealistic rendering that transforms 3D scenes/objects into the visual style of traditional Chinese ink and wash paintings. The project involves 3D transformations, rasterization, lighting, texture mapping, depth testing, and programmable shaders. We will use custom GPU shaders to create these specific effects, apply the knowledge from Lecture 6 to generate ink-wash color gradients by modifying Phong diffuse lighting and Lecture 8 to add noise for creating brushstrokes and rice paper textures. We will also build on techniques from the OpenGL Terrain assignment, including model transformations, surface-normal calculations, lighting, procedural noise, and interactive camera controls. The new topics we need to learn include non-photorealistic rendering, view-dependent contour-line detection, irregular ink-tone generation, and simple screen-space ink diffusion. Our primary technical references would be from Li and Li [1] that focus on animal models, utilizes controllable contour lines, quantized diffuse shading, noise mapping, and paper texture compositing. Our visual style is inspired by the game TENSEI [3]. According to an interview with its development team, the game’s environmental assets were modeled, then covered with hand-painted ink-wash textures, and then rendered with Unity Shader Graph[2]. In contrast, our project will focus on generating the ink-wash appearance procedurally in real time from 3D geometry, surface normals, lighting, textures, and the camera’s viewing direction using custom OpenGL/GLSL shaders. The final program will allow users to move the camera, adjust various ink-wash rendering parameters, and switch between traditional Phong rendering and Chinese ink-wash style rendering.

Currently in progress (11/14)
<img width="1292" height="756" alt="image" src="https://github.com/user-attachments/assets/81e48ae2-47c1-433b-a70a-28274f13d7a2" />



## Extra Features (In Progress)

We will try different NPR methods for the ink paintings and come up with our own method that mimics these styles, compare and contrast to the Li and Li [1]'s papers.

## Expected Code and Middleware

- C++ for application logic, scene management, camera controls, and render-pass management.
- OpenGL for real-time mesh rendering and framebuffer-based post-processing.
- GLSL vertex and fragment shaders for transformations, lighting, contour detection, ink-tone quantization, texture sampling, and final compositing.
- Multiple render passes and framebuffer objects for ink diffusion, edge processing, and paper-texture compositing.
- GLEW for access to OpenGL functionality.
- FreeGLUT for window creation and keyboard/mouse input.
- GLM or the course-provided matrix/vector classes for transformations and vector calculations.
- The course-provided OBJ loader, or a small OBJ-loading library, for importing the animal model.
- `stb_image` or the course ImageIO library for loading noise, brush, and rice-paper textures.
- Blender, if necessary, for inspecting, simplifying, or preparing 3D assets; Blender will not perform the final runtime rendering.
- Git/GitHub for version control and collaboration.


## Controls
The following camera controls are provided by the starter code:

- Left mouse drag: Rotate the camera around the X and Y axes.
- Middle mouse drag: Rotate around the Z axis.
- Ctrl + left mouse drag: Translate along the X and Y axes.
- Ctrl + middle mouse drag: Translate along the Z axis.
- Shift + left mouse drag: Scale along the X and Y axes.
- Shift + middle mouse drag: Scale along the Z axis.
- X key: Save a screenshot.
- P key: Toggle paper texture, brush grain, and the ink-wash map in Method A, or visible paper grain in Method B.
- A key: Show the final Li-inspired Method A rendering.
- B key: Show the final screen-space Method B rendering.
- 0-3 keys: Show Method A final, interior-ink, contour, and combined views.
- L key: Toggle variable-width and broken OBJ strokes in Method A.
- Left / right bracket keys: Decrease / increase Method A's base line width (0.1–6 px for OBJ contours) or Method B's edge thickness.
- J key: Toggle Li and Li's grayscale mapping in Method A. Standard lighting is the default.
- 4 key: Show the Method B object mask.
- 5 key: Show the Method B object-mask edge.
- 6 key: Show the Method B depth edge.
- 7 key: Show the Method B normal edge.
- 8 key: Show the Method B combined edge map.
- 9 key: Show the Method B encoded normal buffer.
- D key: Show the Method B linear-depth buffer.
- M key: Switch between five noise-modulated ink bands (the default) and continuous tones in Method B.
- V key: Toggle screen-space ink diffusion in the final Method B view.
- O / K keys: Decrease / increase Method A's wash strength or Method B's diffusion strength.
- Minus / Plus keys: Decrease / increase Method B's main spread distance (1–6 pixels).
- G key: Toggle the direct G-buffer normal preview.
- Esc key: Exit the program.

## Rendering methods

Method A follows Li and Li [1]. It uses mesh silhouette edges for OBJ
strokes. Depth, diffuse light, and dihedral angle control the base width.
A difference of model-space sinusoids modulates the width, and strokes
end where their width reaches zero. A procedural
grayscale wash texture shapes the transitions between ink levels.
Method A darkens areas away from the light by default. Press J to use the
grayscale mapping of Eq. (6), which maps stronger diffuse light to darker
tones.

Method B's default five-tone mode perturbs the input light before
quantization and smooths the transitions between ink levels, following
Yan et al. [4].

### Screen-space ink diffusion

Method B stores the outlines and wash tones as ink density. Following Yan et
al. [4], it grows attenuated ink one pixel per pass through four neighbors,
then uses eight neighbors to estimate further absorption. The paper texture
modulates attenuation and the minimum ink needed to spread. Two framebuffers
alternate read and write roles, and a final pass composites the retained
strokes and spread ink over the paper. The boundary step approximates ink
uptake without subtracting ink from donors.

## Build and Run

On Ubuntu or WSL, open a terminal in the project root folder (`CSCI580-Chinese-Ink-NPR`) and run:

```
cd Terrain
make
./hw1
```

To preview a local OBJ instead of procedural terrain, pass its path at launch.

```sh
./hw1 --obj "/path/to/model.obj"
```

On Windows, run the following from the project root after building Debug / Win32.
The program loads its shaders relative to the Terrain working directory.

```powershell
Set-Location .\Terrain
& ".\Bin\Debug\OpenGL Terrain.exe" --obj "..\Objects\sparrow.obj"
```

The preview centers and scales the mesh to fit the camera. It uses the project's
ink shader for shading and accepts OBJ geometry, normals, and UVs. Provide a local
OBJ file when running this command.

## Submission Media (In Progress)
`FinalPresentation.mp4`: An OBS-recorded video showing the completed NPR effects from different camera views.

- Online Demo Preview：https://drive.google.com/file/d/1z5bEVnZEdi-tOhbQgKfNxHliSvH8rnT_/view?usp=sharing
- BGM: 花轻舞 - Soulloom苏洛牧

## Relevant Sources
[1] F. Li and S. Li, “Real-time Rendering of 3D Animal Models in Chinese Ink Painting Style,” 2020 International Conference on Culture-oriented Science & Technology (ICCST), Beijing, China, 2020, pp. 284–287. https://doi.org/10.1109/ICCST50977.2020.00061

[2] Dengeki Online, “350円で買える禅アクション『点睛（TENSEI）』インタビュー。水墨画風のデザイン、操作キャラが目になった経緯、エンドレスに遊べる中毒性の秘密を紹介,” July 11, 2024. Available: https://dengekionline.com/article/202407/8658.

[3] Project Pegasus, TENSEI [Video game]. NEURON-AGE, 2024. Available: https://store.steampowered.com/app/2482150/TENSEI/

[4] Yan, M., Wang, J., Shen, Y. et al. A non-photorealistic rendering method based on Chinese ink and wash painting style for 3D mountain models. Heritage Science 10, 186 (2022). https://doi.org/10.1186/s40494-022-00825-z


