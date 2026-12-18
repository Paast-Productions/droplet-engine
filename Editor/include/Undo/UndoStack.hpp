#pragma once
#include <cstddef>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace Droplet::Editor
{
	/// @brief A reversible editor operation.
	/// Commands are pushed after their change has been applied, so the first call is always Undo().
	class UndoCommand
	{
	public:
		virtual ~UndoCommand() = default;

		/// @brief Reverts the change made by the command.
		virtual void Undo() = 0;

		/// @brief Applies the change again after it has been undone.
		virtual void Redo() = 0;

		/// @brief Gets a short description of the command, shown in the editor menus.
		[[nodiscard]] virtual std::string GetName() const = 0;
	};

	/// @brief Keeps the undo and redo history of the editor, limited to a number of steps.
	class UndoStack
	{
	public:
		/// @brief Adds a command whose change has already been applied.
		/// Clears the redo history and drops the oldest steps when the limit is exceeded.
		/// @param p_command The command to add. Null commands are ignored.
		void Push(std::unique_ptr<UndoCommand> p_command);

		/// @brief Undoes the most recent command.
		/// @return False if there was nothing to undo.
		/// @throws Any exception thrown by the command. The command then stays in the undo history.
		bool Undo();

		/// @brief Redoes the most recently undone command.
		/// @return False if there was nothing to redo.
		/// @throws Any exception thrown by the command. The command then stays in the redo history.
		bool Redo();

		/// @brief Removes all undo and redo steps.
		void Clear();

		[[nodiscard]] bool CanUndo() const { return !m_undoSteps.empty(); }
		[[nodiscard]] bool CanRedo() const { return !m_redoSteps.empty(); }

		/// @brief Gets the name of the command that Undo() would revert.
		/// @return The name, or an empty string if there is nothing to undo.
		[[nodiscard]] std::string GetUndoName() const;

		/// @brief Gets the name of the command that Redo() would apply.
		/// @return The name, or an empty string if there is nothing to redo.
		[[nodiscard]] std::string GetRedoName() const;

		/// @brief Sets how many undo steps are kept. Values below 1 are clamped to 1.
		/// Reducing the limit drops the oldest steps.
		/// @param p_maxSteps The maximum number of undo steps.
		void SetMaxSteps(std::size_t p_maxSteps);

		[[nodiscard]] std::size_t GetMaxSteps() const { return m_maxSteps; }

	private:
		/// @brief Drops the oldest undo steps until the limit is respected.
		void TrimToMaxSteps();

		std::deque<std::unique_ptr<UndoCommand>> m_undoSteps;
		std::vector<std::unique_ptr<UndoCommand>> m_redoSteps;
		std::size_t m_maxSteps = 100;
	};
}
