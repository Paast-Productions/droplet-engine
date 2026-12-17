#include <Undo/UndoStack.hpp>
#include <algorithm>

using namespace Droplet::Editor;

void UndoStack::Push(std::unique_ptr<UndoCommand> p_command)
{
	if (!p_command)
	{
		return;
	}

	m_redoSteps.clear();
	m_undoSteps.push_back(std::move(p_command));
	TrimToMaxSteps();
}

bool UndoStack::Undo()
{
	if (m_undoSteps.empty())
	{
		return false;
	}

	// The command only moves to the redo history once it has been undone successfully
	UndoCommand &command = *m_undoSteps.back();
	command.Undo();

	m_redoSteps.push_back(std::move(m_undoSteps.back()));
	m_undoSteps.pop_back();
	return true;
}

bool UndoStack::Redo()
{
	if (m_redoSteps.empty())
	{
		return false;
	}

	UndoCommand &command = *m_redoSteps.back();
	command.Redo();

	m_undoSteps.push_back(std::move(m_redoSteps.back()));
	m_redoSteps.pop_back();
	TrimToMaxSteps();
	return true;
}

void UndoStack::Clear()
{
	m_undoSteps.clear();
	m_redoSteps.clear();
}

std::string UndoStack::GetUndoName() const
{
	return m_undoSteps.empty() ? std::string() : m_undoSteps.back()->GetName();
}

std::string UndoStack::GetRedoName() const
{
	return m_redoSteps.empty() ? std::string() : m_redoSteps.back()->GetName();
}

void UndoStack::SetMaxSteps(std::size_t p_maxSteps)
{
	m_maxSteps = std::max<std::size_t>(p_maxSteps, 1);
	TrimToMaxSteps();
}

void UndoStack::TrimToMaxSteps()
{
	while (m_undoSteps.size() > m_maxSteps)
	{
		m_undoSteps.pop_front();
	}
}
