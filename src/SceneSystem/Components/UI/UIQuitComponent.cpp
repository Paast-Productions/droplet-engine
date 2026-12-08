#include "UIQuitComponent.hpp"

void Droplet::Scene::UIQuitComponent::Quit()
{
	SDL_Event event = {0};
	event.type = SDL_EVENT_QUIT;
	
	SDL_PushEvent(&event);
}
