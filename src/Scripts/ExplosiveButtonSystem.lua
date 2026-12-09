local ExplosiveButtonSystem = {}
ExplosiveButtonSystem.canExplode = false

function ExplosiveButtonSystem.SetCanExplode(value)
    ExplosiveButtonSystem.canExplode = value
end


function ExplosiveButtonSystem.GetCanExplode()
    return ExplosiveButtonSystem.canExplode
end

return ExplosiveButtonSystem