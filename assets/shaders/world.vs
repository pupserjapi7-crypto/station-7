#version 330

// Standard-Attribute von raylib (werden von DrawMesh automatisch gebunden)
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;

// Von raylib pro DrawModel gesetzte Uniforms
uniform mat4 mvp;        // Model * View * Projection
uniform mat4 matModel;   // Model-Matrix
uniform mat4 matNormal;  // Normalen-Matrix (inverse-transpose)

out vec2 fragTexCoord;
out vec3 fragPosition;   // Weltkoordinaten
out vec3 fragNormal;

void main()
{
    fragTexCoord = vertexTexCoord;
    vec4 worldPos = matModel * vec4(vertexPosition, 1.0);
    fragPosition = worldPos.xyz;
    fragNormal   = mat3(matNormal) * vertexNormal;
    gl_Position  = mvp * vec4(vertexPosition, 1.0);
}
