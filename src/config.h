#pragma once

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/noise.hpp>

#include <vector>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

#define M_PI 3.14159265

template<typename T>
void initBuffer(int index, GLuint& ssbo, const std::vector<T>& data) {
    glGenBuffers(1, &ssbo);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER, data.size() * sizeof(T), data.data(), GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, index, ssbo);
}

template<typename T>
void sendDataToGPU(GLuint& ssbo, const std::vector<T>& data) {
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssbo);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, data.size() * sizeof(T), data.data());

}

template<typename T>
void getDataFromGPU(GLuint& ssbo, std::vector<T>& data) {
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssbo);
    glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, data.size() * sizeof(T), data.data());
}

inline void dispatchCompute(GLuint prog, int numX = 1, int numY = 1, int numZ = 1) {
    glUseProgram(prog);
    glDispatchCompute(numX, numY, numZ);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
}
