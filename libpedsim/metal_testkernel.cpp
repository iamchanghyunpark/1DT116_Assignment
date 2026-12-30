// Adds two vectors on the GPU of an Apple computer, to test whether Metal works.
#include "metal_testkernel.h"
#include "metal-cpp/Metal.hpp"

#include <stdio.h>

// The code that runs on the GPU. It is compiled when the program starts.
static const char *kernelSource = R"METAL(
#include <metal_stdlib>
using namespace metal;

kernel void addKernel(
	device int *c [[buffer(0)]],
	const device int *a [[buffer(1)]],
	const device int *b [[buffer(2)]],
	uint i [[thread_position_in_grid]])
{
	c[i] = a[i] + b[i];
}
)METAL";

static bool addWithMetal(int *c, const int *a, const int *b, unsigned int size);

int metal_test()
{
	static int tested = 0;

	const int arraySize = 5;
	const int a[arraySize] = { 1, 2, 3, 4, 5 };
	const int b[arraySize] = { 10, 20, 30, 40, 50 };
	int c[arraySize] = { 0 };

	if (tested == 1)
		return 0;
	tested = 1;

	// Add vectors in parallel.
	if (!addWithMetal(c, a, b, arraySize)) {
		fprintf(stderr, "Metal does not seem to be working properly.\n"); // This is not a good thing
		return 1;
	}

	printf("{1,2,3,4,5} + {10,20,30,40,50} = {%d,%d,%d,%d,%d}\n",
		c[0], c[1], c[2], c[3], c[4]);
	fprintf(stderr, "Metal functionality test succeeded.\n"); // This is a good thing
	return 0;
}

static NS::String *toString(const char *text)
{
	return NS::String::string(text, NS::UTF8StringEncoding);
}

static bool failed(const char *what, NS::Error *error)
{
	fprintf(stderr, "%s failed!\n", what);
	if (error != nullptr) fprintf(stderr, "%s\n", error->localizedDescription()->utf8String());
	return false;
}

// Helper function for using Metal to add vectors in parallel.
static bool addWithMetal(int *c, const int *a, const int *b, unsigned int size)
{
	// Frees the temporary Metal objects at the end of this function
	NS::SharedPtr<NS::AutoreleasePool> pool = NS::TransferPtr(NS::AutoreleasePool::alloc()->init());

	// Find the GPU
	NS::SharedPtr<MTL::Device> device = NS::TransferPtr(MTL::CreateSystemDefaultDevice());
	if (!device) return failed("Finding a GPU", nullptr);

	// Compile the kernel. In a simulation, do this only once, and not in every step.
	NS::Error *error = nullptr;
	NS::SharedPtr<MTL::Library> library = NS::TransferPtr(device->newLibrary(toString(kernelSource), nullptr, &error));
	if (!library) return failed("Compiling the kernel", error);
	NS::SharedPtr<MTL::Function> function = NS::TransferPtr(library->newFunction(toString("addKernel")));
	if (!function) return failed("Finding the kernel", nullptr);
	NS::SharedPtr<MTL::ComputePipelineState> pipeline =
		NS::TransferPtr(device->newComputePipelineState(function.get(), &error));
	if (!pipeline) return failed("Creating the pipeline", error);
	NS::SharedPtr<MTL::CommandQueue> queue = NS::TransferPtr(device->newCommandQueue());

	// Allocate buffers for three vectors (two input, one output), in memory that the
	// CPU and the GPU share. The input is copied into the buffers.
	const MTL::ResourceOptions shared = MTL::ResourceStorageModeShared;
	NS::SharedPtr<MTL::Buffer> buffer_a = NS::TransferPtr(device->newBuffer(a, size * sizeof(int), shared));
	NS::SharedPtr<MTL::Buffer> buffer_b = NS::TransferPtr(device->newBuffer(b, size * sizeof(int), shared));
	NS::SharedPtr<MTL::Buffer> buffer_c = NS::TransferPtr(device->newBuffer(size * sizeof(int), shared));
	if (!buffer_a || !buffer_b || !buffer_c) return failed("Allocating the buffers", nullptr);

	// Describe the work: run the kernel with one thread for each element.
	MTL::CommandBuffer *commands = queue->commandBuffer();
	MTL::ComputeCommandEncoder *encoder = commands->computeCommandEncoder();
	encoder->setComputePipelineState(pipeline.get());
	encoder->setBuffer(buffer_c.get(), 0, 0); // buffer, offset, index
	encoder->setBuffer(buffer_a.get(), 0, 1);
	encoder->setBuffer(buffer_b.get(), 0, 2);
	encoder->dispatchThreads(MTL::Size(size, 1, 1), MTL::Size(pipeline->threadExecutionWidth(), 1, 1));
	encoder->endEncoding();

	// Start the work, and wait for the kernel to finish.
	commands->commit();
	commands->waitUntilCompleted();
	if (commands->status() != MTL::CommandBufferStatusCompleted) return failed("Running the kernel", commands->error());

	// Read the result directly from the shared memory.
	const int *result = (const int*)buffer_c->contents();
	for (unsigned int i = 0; i < size; i++) c[i] = result[i];
	return true;
}
