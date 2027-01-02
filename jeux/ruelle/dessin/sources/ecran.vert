#version 450
#ifdef VULKAN
#define gl_VertexID gl_VertexIndex
#endif
layout(location=0) out vec2 uv;
void main(){ vec2 q=vec2(gl_VertexID==1?2.:0.,gl_VertexID==2?2.:0.); uv=q; gl_Position=vec4(q*2.-1.,0.,1.); }
