#pragma once
#include <m2/model/ModelData.h>
#include <array>
namespace m2::model {
using Matrix4=std::array<float,16>;
struct AttachmentPose {unsigned frames=0,hands=0;float fps=0,duration=0;std::vector<Matrix4> matrices;};
// Frame-major original world-bone transforms. Failed decoding clears output.
bool DecodeAttachment(const void*,std::size_t,AttachmentPose&,std::string&);
// Uses the body's adjacent frame sample, including its clip start/loop time.
// Linear matrix interpolation equals interpolation of the attached vertices.
bool SampleAttachment(const AttachmentPose&,const FrameSample&,unsigned hand,Matrix4&);
Matrix4 BlendAttachment(const Matrix4& from,const Matrix4& to,float alpha);
Matrix4 ComposeAttachment(const Matrix4& parent,const Matrix4& child);
}
