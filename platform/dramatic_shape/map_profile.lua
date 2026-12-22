-- Build-time adapter from Wishes' packed Emerald layout to Dramatic Shape's map API.
local root, mapPath, width, height, primary, secondary, outPath, pair = unpack(arg)
width, height = assert(tonumber(width)), assert(tonumber(height))
local function bytes(path)
    local file = assert(io.open(path, "rb"))
    local contents = file:read("*a")
    file:close()
    return contents
end
local function word(blob, index)
    local low, high = blob:byte(index * 2 + 1, index * 2 + 2)
    return low and (low + high * 256) or 0
end
local blocks = bytes(mapPath)
assert(#blocks == width * height * 2, "layout dimensions disagree with blockdata")
local banks = {bytes(primary), bytes(secondary)}
local function attributes(id)
    local value = word(banks[id < 512 and 1 or 2], id % 512)
    return value % 256, math.floor(value / 4096) % 16
end
local modules = {}
local host = {}
function host.data(name)
    return assert(loadfile(root .. "/data/" .. name .. ".lua"))()
end
function host.require(name)
    if not modules[name] then
        modules[name] = assert(loadfile(root .. "/lib/" .. name .. ".lua"))(host)
    end
    return modules[name]
end
local tileset = {id=pair, blockTiles=2, blockCells=1, behaviourBytes=true}
local def = {width=width, height=height, outdoor=arg[10] ~= "0", tileset=pair,
             blocks={}, collisionCells={}, elevationCells={}}
local map = {doorTiles={},def=def, tileset=tileset, id=mapPath, widthCells=width, heightCells=height}
for i=0,width*height-1 do
    local cell = word(blocks, i)
    def.blocks[i+1] = cell % 1024
    def.collisionCells[i+1] = math.floor(cell/1024) % 4
    def.elevationCells[i+1] = math.floor(cell/4096)
end
function map:blockAt(x,y)
    if x >= 0 and y >= 0 and x < width and y < height then
        return def.blocks[y*width+x+1]
    end
end
function map:cellBehaviour(x,y) return attributes(self:blockAt(x,y) or 0) end
local world = {generation=3, tileset=tileset, pair=tileset, bottom=banks[1],
               cols=16, cell=16, metatiles=512+#banks[2]/2, attributes=attributes}
Game = {data={}, overworld={gen3WorldFor=function() return world end}}
function map:isWalkableCell(x,y)
    return self:blockAt(x,y) ~= nil and def.collisionCells[y*width+x+1] == 0
end
function map:tileAt(x,y)
    return (self:blockAt(math.floor(x/2),math.floor(y/2)) or 0)*4+(y%2)*2+x%2
end
local warps={}
for wx,wy in (arg[11] or ""):gmatch("(%d+),(%d+)") do
    warps[tonumber(wy)*width+tonumber(wx)]={x=tonumber(wx), y=tonumber(wy)}
end
function map:warpAtCell(x,y) return warps[y*width+x] end
function map:cellTile(x,y) return self:tileAt(2*x,2*y+1) end
function map:isWaterCell(x,y)
    local b=self:cellBehaviour(x,y)
    return b >= 0x10 and b <= 0x15
end
function map:isGrassCell(x,y)
    local b=self:cellBehaviour(x,y)
    return b==2 or b==3
end
package.loaded["src.world.Map"] = {isOutdoor=function(d) return d.outdoor end}
package.loaded["src.render.Assets"] = {register=function() end, image=function() return nil end, imageData=function() return nil end}
package.loaded["src.render.TileRenderer"] = {borderBlockFor=function() return nil end,defaultAnimatedTiles=function() return {} end}
package.loaded["src.render.PaletteFX"] = {usesGbcPack=function() return false end}
local gen3 = host.require("Gen3")
local context = assert(gen3.forMap(map))
local output = assert(io.open(outPath, "w"))
for y=0,height-1 do
    for x=0,width-1 do
        local class = context.classAt(x,y)
        output:write(("%s\t%d\n"):format(class or "ground", context.groundHeight(x,y) or 0))
    end
end
output:close()

if arg[9] then
    local verts, indices, quads = host.require("ChunkMesher").geometry(map,true,nil,false)
    assert(quads > 0 and #indices == 6*quads)
    local ffi = require("ffi")
    local vertices = ffi.new("float[?]", #verts*6)
    for i, vertex in ipairs(verts) do
        for k=1,6 do vertices[(i-1)*6+k-1]=vertex[k] end
    end
    local triangles = ffi.new("uint32_t[?]", #indices)
    for i, index in ipairs(indices) do triangles[i-1]=index-1 end
    local sizes = ffi.new("uint32_t[2]",#verts,#indices)
    local file=assert(io.open(arg[9],"wb"))
    file:write(ffi.string(sizes,8),ffi.string(vertices,ffi.sizeof(vertices)),ffi.string(triangles,ffi.sizeof(triangles)))
    file:close()
end
