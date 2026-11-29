#version 150

uniform int changeView;

out vec4 c;

void main()
{
    vec3 inkColor;

    if (changeView == 0){
        inkColor = vec3(0.04, 0.045, 0.04); //ink-black
    }else{
        inkColor = vec3(0.0); //pure black
    }

    c = vec4(inkColor, 1.0);
}