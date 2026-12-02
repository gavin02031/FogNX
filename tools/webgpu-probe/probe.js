const output=document.querySelector("#report"),run=document.querySelector("#run");
let lines=[];
function report(s){lines.push(s);output.textContent=lines.join("\n");}
const deadline=(promise,ms=15000)=>{let timer;return Promise.race([promise,new Promise((_,reject)=>{timer=setTimeout(()=>reject(new Error("timeout")),ms);})]).finally(()=>clearTimeout(timer));};
async function test(){
 run.disabled=true;lines=[];let device;let stage="context";
 const buffers=[],textures=[];
 try{
 report("FogNX WebGPU probe v0.4.0");report("secureContext="+isSecureContext);
 if(!navigator.gpu)throw Error("navigator.gpu unavailable");
 stage="adapter";const adapter=await deadline(navigator.gpu.requestAdapter({powerPreference:"high-performance"}));
 if(!adapter)throw Error("no adapter");
 report("PASS adapter");report("features="+[...adapter.features].sort().join(","));
 for(const key of ["maxTextureDimension2D","maxBufferSize","maxStorageBufferBindingSize","maxBindGroups","maxComputeInvocationsPerWorkgroup"])report(key+"="+adapter.limits[key]);
 stage="device";device=await deadline(adapter.requestDevice());report("PASS device");
 device.addEventListener("uncapturederror",e=>report("GPU ERROR "+e.error.message));
 device.pushErrorScope("validation");
 stage="compute";
 const storage=device.createBuffer({size:16,usage:GPUBufferUsage.STORAGE|GPUBufferUsage.COPY_SRC});buffers.push(storage);
 const read=device.createBuffer({size:256,usage:GPUBufferUsage.COPY_DST|GPUBufferUsage.MAP_READ});buffers.push(read);
 const module=device.createShaderModule({code:"@group(0) @binding(0) var<storage,read_write> data: array<u32>; @compute @workgroup_size(4) fn main(@builtin(global_invocation_id) id: vec3<u32>) { data[id.x] = id.x * 3u + 7u; }"});
 const pipeline=await deadline(device.createComputePipelineAsync({layout:"auto",compute:{module,entryPoint:"main"}}));
 const group=device.createBindGroup({layout:pipeline.getBindGroupLayout(0),entries:[{binding:0,resource:{buffer:storage}}]});
 let enc=device.createCommandEncoder(),pass=enc.beginComputePass();pass.setPipeline(pipeline);pass.setBindGroup(0,group);pass.dispatchWorkgroups(1);pass.end();enc.copyBufferToBuffer(storage,0,read,0,16);device.queue.submit([enc.finish()]);
 await deadline(read.mapAsync(GPUMapMode.READ));let result=Array.from(new Uint32Array(read.getMappedRange(0,16)));read.unmap();
 if(result.join(",")!=="7,10,13,16")throw Error("incorrect compute readback "+result);
 report("PASS WGSL compute and readback "+result);
 stage="render";const texture=device.createTexture({size:[4,4],format:"rgba8unorm",usage:GPUTextureUsage.RENDER_ATTACHMENT|GPUTextureUsage.COPY_SRC});textures.push(texture);
 enc=device.createCommandEncoder();let render=enc.beginRenderPass({colorAttachments:[{view:texture.createView(),loadOp:"clear",storeOp:"store",clearValue:{r:0,g:1,b:0,a:1}}]});render.end();
 const pixel=device.createBuffer({size:1024,usage:GPUBufferUsage.COPY_DST|GPUBufferUsage.MAP_READ});buffers.push(pixel);
 enc.copyTextureToBuffer({texture},{buffer:pixel,bytesPerRow:256},[4,4]);device.queue.submit([enc.finish()]);
 await deadline(pixel.mapAsync(GPUMapMode.READ));const bytes=new Uint8Array(pixel.getMappedRange());let good=true;for(let y=0;y<4;y++)for(let x=0;x<4;x++){const i=y*256+x*4;good=good&&bytes[i]===0&&bytes[i+1]===255&&bytes[i+2]===0&&bytes[i+3]===255;}pixel.unmap();if(!good)throw Error("incorrect texture readback");
 report("PASS render attachment and texture readback");
 stage="presentation";const canvas=document.querySelector("#canvas"),context=canvas.getContext("webgpu");if(!context)throw Error("no canvas context");
 context.configure({device,format:navigator.gpu.getPreferredCanvasFormat(),alphaMode:"opaque"});
 enc=device.createCommandEncoder();render=enc.beginRenderPass({colorAttachments:[{view:context.getCurrentTexture().createView(),loadOp:"clear",storeOp:"store",clearValue:{r:.05,g:.7,b:.3,a:1}}]});render.end();device.queue.submit([enc.finish()]);await deadline(device.queue.onSubmittedWorkDone());
 stage="validation";const error=await deadline(device.popErrorScope());if(error)throw Error(error.message);
 report("PASS canvas submission (visually confirm green rectangle)");report("RESULT=BASELINE_PASS");
 // Keep the presented canvas alive until the next run; old device is cleaned up then.
 if(window.lastProbeDevice)window.lastProbeDevice.destroy();window.lastProbeDevice=device;device=undefined;
 }catch(e){report("FAIL "+stage+": "+e.message);report("RESULT=BASELINE_FAIL");}
 finally{for(const b of buffers)b.destroy();for(const t of textures)t.destroy();if(device)device.destroy();run.disabled=false;}
}
run.addEventListener("click",test);
document.querySelector("#save").addEventListener("click",()=>{const url=URL.createObjectURL(new Blob([lines.join("\n")+"\n"],{type:"text/plain"}));const a=document.createElement("a");a.href=url;a.download="fognx-webgpu-report.txt";a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);});
